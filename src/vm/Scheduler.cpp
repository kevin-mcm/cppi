/// @file Scheduler.cpp
/// @brief Implementation of Scheduler.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "vm/Scheduler.hpp"

#include <algorithm>

namespace cppi::detail {

namespace {

constexpr std::int64_t kMicrosecond = 1'000;
constexpr std::int64_t kMillisecond = 1'000'000;
/// A thread can ask in a row for something this many times before its clock jumps.
constexpr std::uint32_t kFreeSpins = 1'000;
/// Two questions further apart than this are not in a row.
constexpr std::int64_t kSpinGap = 100 * Scheduler::kInstruction;

/// `time` moved `delta` forward, without going past the last moment that can be written.
std::int64_t later(std::int64_t time, std::int64_t delta) {
    return delta >= Scheduler::kNever - 1 - time ? Scheduler::kNever - 1 : time + std::max<std::int64_t>(0, delta);
}

}  // namespace

Scheduler::Scheduler() : running_(&threads_[kMain]) {}

// =============================================================================
// Threads
// =============================================================================

std::uint32_t Scheduler::start() {
    const std::uint32_t id = next_id_++;
    Thread& thread = threads_[id];
    thread.id = id;
    thread.time = running_->time;
    limit_ = std::min(limit_, later(thread.time, kSlice));
    ++alive_;
    return id;
}

void Scheduler::end() {
    running_->state = Thread::State::Ended;
    --alive_;
    while (Thread* waiting = first_waiting(Wait::Join, running_->id)) {
        wake(*waiting);
    }
}

bool Scheduler::join(std::uint32_t id) {
    const auto it = threads_.find(id);
    if (it == threads_.end()) {
        return false;
    }
    if (it->second.state == Thread::State::Ended) {
        running_->time = std::max(running_->time, it->second.time);
        return false;
    }
    block(Wait::Join, id, -1);
    return true;
}

void Scheduler::detach(std::uint32_t id) {
    const auto it = threads_.find(id);
    if (it != threads_.end()) {
        it->second.detached = true;
    }
}

// =============================================================================
// Turns
// =============================================================================

Scheduler::Thread* Scheduler::next() {
    const auto moment = [](const Thread& thread) {
        switch (thread.state) {
            case Thread::State::Ready: return thread.time;
            case Thread::State::Waiting: return thread.deadline;
            default: return kNever;
        }
    };
    Thread* first = nullptr;
    std::int64_t earliest = kNever;
    std::int64_t second = kNever;
    for (auto& [id, thread] : threads_) {
        const std::int64_t at = moment(thread);
        if (at < earliest) {
            second = earliest;
            earliest = at;
            first = &thread;
        } else {
            second = std::min(second, at);
        }
    }
    if (first == nullptr) {
        return nullptr;
    }
    if (first->state == Thread::State::Waiting) {
        first->state = Thread::State::Ready;  // its time ran out
        first->time = std::max(first->time, first->deadline);
        first->result = false;
    }
    limit_ = second == kNever ? kNever : later(second, kSlice);
    running_ = first;
    return first;
}

// =============================================================================
// Time
// =============================================================================

std::int64_t Scheduler::now() {
    spin();
    clock_ = std::max(clock_, running_->time);
    running_->time = clock_;
    return clock_;
}

void Scheduler::sleep(std::int64_t time) {
    running_->time = later(running_->time, time);
}

void Scheduler::yield() {
    spin();
    running_->time = later(running_->time, kMicrosecond);
    running_->last_spin = running_->time;
    limit_ = alive_ > 1 ? std::min(limit_, running_->time - 1) : limit_;
}

void Scheduler::spin(std::uint32_t what) {
    Thread& me = *running_;
    if (me.asked != what || me.time - me.last_spin > kSpinGap) {
        me.spins = 0;
    }
    me.asked = what;
    if (++me.spins > kFreeSpins) {
        const std::uint32_t times = std::min<std::uint32_t>(me.spins - kFreeSpins - 1, 10);
        std::int64_t jump = std::min(kMicrosecond << times, kMillisecond);
        // Not past the moment when another thread wakes up: it may bring what this one wants.
        for (const auto& [id, thread] : threads_) {
            const std::int64_t at = thread.state == Thread::State::Waiting ? thread.deadline : thread.time;
            if (thread.state != Thread::State::Ended && at > me.time) {
                jump = std::min(jump, at - me.time);
            }
        }
        me.time = later(me.time, jump);
    }
    me.last_spin = me.time;
}

// =============================================================================
// Waiting
// =============================================================================

void Scheduler::block(Wait wait, std::uint32_t target, std::int64_t limit) {
    Thread& me = *running_;
    me.state = Thread::State::Waiting;
    me.wait = wait;
    me.target = target;
    me.deadline = limit < 0 ? kNever : later(me.time, limit);
    me.turn = ++turns_;
    me.result = false;
}

void Scheduler::wake(Thread& thread) {
    thread.state = Thread::State::Ready;
    thread.time = std::max(thread.time, running_->time);
    thread.result = true;
    limit_ = std::min(limit_, later(thread.time, kSlice));
}

Scheduler::Thread* Scheduler::first_waiting(Wait wait, std::uint32_t target) {
    Thread* first = nullptr;
    for (auto& [id, thread] : threads_) {
        if (thread.state == Thread::State::Waiting && thread.wait == wait && thread.target == target &&
            (first == nullptr || thread.turn < first->turn)) {
            first = &thread;
        }
    }
    return first;
}

// =============================================================================
// Locks and condition variables
// =============================================================================

bool Scheduler::take(Thread& thread, const LockCells& cells, Mode mode, bool first) {
    if (mode == Mode::Shared) {
        // A writer that waits goes before the readers that come after it, or its turn might never come.
        const Thread* waiting = first ? nullptr : first_waiting(Wait::Lock, cells.address);
        if (*cells.owner != 0 || waiting != nullptr) {
            return false;
        }
        --*cells.depth;
        thread.shared.push_back(cells.address);
        return true;
    }
    if (mode == Mode::Recursive && *cells.owner == thread.id) {
        ++*cells.depth;
        return true;
    }
    if (*cells.owner != 0 || *cells.depth != 0) {
        return false;
    }
    *cells.owner = thread.id;
    *cells.depth = 1;
    return true;
}

bool Scheduler::lock(const LockCells& cells, Mode mode, std::int64_t limit) {
    if (take(*running_, cells, mode, limit == 0)) {
        return true;
    }
    if (limit == 0) {
        spin();
        return false;
    }
    block(Wait::Lock, cells.address, limit);
    running_->mode = mode;
    return false;
}

bool Scheduler::unlock(const LockCells& cells, Mode mode) {
    if (mode == Mode::Shared) {
        const auto held = std::ranges::find(running_->shared, cells.address);
        if (held == running_->shared.end()) {
            return false;
        }
        running_->shared.erase(held);
        ++*cells.depth;
    } else {
        if (*cells.owner != running_->id) {
            return false;
        }
        if (--*cells.depth == 0) {
            *cells.owner = 0;
        }
    }
    hand_over(cells);
    return true;
}

void Scheduler::hand_over(const LockCells& cells) {
    while (Thread* first = first_waiting(Wait::Lock, cells.address)) {
        if (!take(*first, cells, first->mode, true)) {
            return;
        }
        wake(*first);
    }
}

void Scheduler::wait(std::uint32_t address, std::int64_t limit) {
    block(Wait::Condition, address, limit);
}

void Scheduler::notify(std::uint32_t address, bool all) {
    while (Thread* first = first_waiting(Wait::Condition, address)) {
        wake(*first);
        if (!all) {
            return;
        }
    }
}

std::optional<std::uint32_t> Scheduler::holder(const LockCells& cells) const {
    if (*cells.owner != 0) {
        return static_cast<std::uint32_t>(*cells.owner);
    }
    for (const auto& [id, thread] : threads_) {
        if (std::ranges::find(thread.shared, cells.address) != thread.shared.end()) {
            return id;
        }
    }
    return std::nullopt;
}

}  // namespace cppi::detail
