/// @file RaceDetector.cpp
/// @brief Implementation of RaceDetector.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "vm/RaceDetector.hpp"

#include <algorithm>
#include <iterator>

namespace cppi::detail {

void RaceDetector::reset(std::uint32_t main) {
    threads_.clear();
    last_epoch_.assign(1, 0);
    free_slots_.clear();
    published_.clear();
    pages_.clear();
    readers_.clear();
    Thread& thread = threads_[main];
    thread.id = main;
    thread.clock.assign(1, 1);
    running_ = &thread;
}

void RaceDetector::merge(Clock& into, const Clock& from) {
    if (into.size() < from.size()) {
        into.resize(from.size(), 0);
    }
    for (std::size_t i = 0; i < from.size(); ++i) {
        into[i] = std::max(into[i], from[i]);
    }
}

// =============================================================================
// Threads
// =============================================================================

void RaceDetector::start(std::uint32_t creator, std::uint32_t thread) {
    Thread& parent = threads_.at(creator);
    Thread& child = threads_[thread];
    child.id = thread;
    child.clock = parent.clock;
    ++parent.clock[parent.slot];
    // The place of a thread that ended can be used again by one that comes after all it did.
    const auto covered = std::ranges::find_if(free_slots_, [&](std::uint32_t slot) {
        return slot < child.clock.size() && child.clock[slot] >= last_epoch_[slot];
    });
    if (covered != free_slots_.end()) {
        child.slot = *covered;
        free_slots_.erase(covered);
    } else {
        child.slot = static_cast<std::uint32_t>(last_epoch_.size());
        last_epoch_.push_back(0);
    }
    if (child.clock.size() <= child.slot) {
        child.clock.resize(std::size_t{child.slot} + 1, 0);
    }
    child.clock[child.slot] = last_epoch_[child.slot] + 1;
}

void RaceDetector::end(std::uint32_t thread) {
    const Thread& ended = threads_.at(thread);
    last_epoch_[ended.slot] = ended.clock[ended.slot];
    free_slots_.push_back(ended.slot);
}

void RaceDetector::join(std::uint32_t thread, std::uint32_t ended) {
    const auto it = threads_.find(ended);
    if (it != threads_.end()) {
        merge(threads_.at(thread).clock, it->second.clock);
        threads_.erase(it);
    }
}

// =============================================================================
// Order
// =============================================================================

void RaceDetector::acquire(std::uint32_t address, bool reader) {
    const auto it = published_.find(address);
    if (it == published_.end()) {
        return;
    }
    merge(running_->clock, it->second.writers);
    if (!reader) {
        merge(running_->clock, it->second.readers);
    }
}

void RaceDetector::release(std::uint32_t address, Release how) {
    Published& published = published_[address];
    switch (how) {
        case Release::Replace:
            published.writers = running_->clock;
            published.readers.clear();
            break;
        case Release::Join: merge(published.writers, running_->clock); break;
        case Release::Readers: merge(published.readers, running_->clock); break;
    }
    advance();
}

// =============================================================================
// Accesses
// =============================================================================

RaceDetector::Cell& RaceDetector::cell(std::uint32_t address) {
    const std::size_t page = address / kPageCells;
    if (page >= pages_.size()) {
        pages_.resize(page + 1);
    }
    if (pages_[page] == nullptr) {
        pages_[page] = std::make_unique<Page>();
    }
    return (*pages_[page])[address % kPageCells];
}

std::optional<RaceDetector::Access> RaceDetector::read(std::uint32_t address, std::uint32_t pc) {
    Cell& c = cell(address);
    if (c.write.epoch != 0 && !before(c.write)) {
        return c.write;
    }
    const Access mine = access(pc);
    if (c.read.slot == kMany) {
        std::vector<Access>& readers = readers_[address];
        const auto same = std::ranges::find(readers, mine.slot, &Access::slot);
        if (same != readers.end()) {
            *same = mine;
        } else {
            readers.push_back(mine);
        }
    } else if (c.read.epoch == 0 || before(c.read)) {
        c.read = mine;  // what comes after this read also comes after the one that was there
    } else {
        readers_[address] = {c.read, mine};
        c.read.slot = kMany;
    }
    return std::nullopt;
}

std::optional<RaceDetector::Access> RaceDetector::write(std::uint32_t address, std::uint32_t pc) {
    Cell& c = cell(address);
    if (c.write.epoch != 0 && !before(c.write)) {
        return c.write;
    }
    if (c.read.slot == kMany) {
        const std::vector<Access>& readers = readers_[address];
        const auto race = std::ranges::find_if_not(readers, [this](const Access& a) { return before(a); });
        if (race != readers.end()) {
            return *race;
        }
        readers_.erase(address);
    } else if (c.read.epoch != 0 && !before(c.read)) {
        return c.read;
    }
    c.write = access(pc);
    c.read = Access{};
    return std::nullopt;
}

void RaceDetector::forget(std::uint32_t address, std::uint32_t cells) {
    const std::uint32_t end = address + cells;
    published_.erase(published_.lower_bound(address), published_.lower_bound(end));
    for (std::uint32_t at = address; at < end;) {
        const std::uint32_t page = at / kPageCells;
        const std::uint32_t last = std::min(end, (page + 1) * kPageCells);
        if (page < pages_.size() && pages_[page] != nullptr) {
            for (std::uint32_t i = at; i < last; ++i) {
                Cell& c = (*pages_[page])[i % kPageCells];
                if (c.read.slot == kMany) {
                    readers_.erase(i);
                }
                c = Cell{};
            }
        }
        at = last;
    }
}

}  // namespace cppi::detail
