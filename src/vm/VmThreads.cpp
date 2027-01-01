/// @file VmThreads.cpp
/// @brief The threads of the virtual machine: what the library asks for, the turns and the data races.
///
/// A thread can only lose its turn before an instruction of the player's. So what
/// the library does in one call (the count of a std::shared_ptr, a wait that gives
/// its lock back first) happens at once, as it has to.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/Intrinsics.hpp"
#include "support/DiagnosticFactory.hpp"
#include "vm/Vm.hpp"

#include <cppi/ExecutionObserver.hpp>

#include <algorithm>
#include <utility>

namespace cppi::detail {

using sema::Intrinsic;

namespace {

/// What __cppi_atomic_begin() is told.
enum class AtomicOperation : std::uint8_t { Load, Store, Both };
/// std::memory_order, in the order of the standard.
enum class MemoryOrder : std::uint8_t { Relaxed, Consume, Acquire, Release, AcquireRelease, Sequential };

bool acquires(MemoryOrder order) {
    return order != MemoryOrder::Relaxed && order != MemoryOrder::Release;
}
bool releases(MemoryOrder order) {
    return order == MemoryOrder::Release || order >= MemoryOrder::AcquireRelease;
}

/// The class of a lock without a name.
const char* class_of(Scheduler::Mode mode) {
    switch (mode) {
        case Scheduler::Mode::Recursive: return "std::recursive_mutex";
        case Scheduler::Mode::Shared: return "std::shared_mutex";
        default: return "std::mutex";
    }
}

}  // namespace

Vm::Threads& Vm::threads() {
    if (threads_ == nullptr) {
        threads_ = std::make_unique<Threads>();
    }
    return *threads_;
}

void Vm::set_concurrent(bool concurrent) {
    if (concurrent == concurrent_) {
        return;
    }
    Threads& t = threads();
    t.races.reset(Scheduler::kMain);
    if (!concurrent) {
        t.slept = t.scheduler.running().time - elapsed();
    }
    concurrent_ = concurrent;
    watched_ = concurrent || options_.observer != nullptr;
}

void Vm::check_alone() {
    if (concurrent_ && !threads_->detached && threads_->scheduler.threads().size() == 1) {
        set_concurrent(false);
    }
}

// =============================================================================
// Turns
// =============================================================================

void Vm::after_step(std::size_t executed) {
    if (options_.observer != nullptr) {
        options_.observer->on_step(program_->locations[executed], budget_.used());
    }
    if (threads_ == nullptr) {
        return;
    }
    Scheduler& scheduler = threads_->scheduler;
    if (concurrent_ && program_->locations[executed].begin.line != 0) {
        scheduler.tick();
    }
    const bool stopped = scheduler.running().state != Scheduler::Thread::State::Ready;
    if (stopped || (concurrent_ && scheduler.turn_over() && program_->locations[pc_].begin.line != 0)) {
        switch_thread();
    }
    if (concurrent_ && status_ == RunStatus::Running) {
        track(code_[pc_]);
    }
    watched_ = concurrent_ || options_.observer != nullptr;
}

void Vm::exchange(Context& context) noexcept {
    std::swap(stack_, context.stack);
    std::swap(frames_, context.frames);
    std::swap(pc_, context.pc);
    std::swap(last_line_, context.last_line);
    std::swap(handlers_, context.handlers);
    std::swap(in_flight_, context.in_flight);
    std::swap(caught_, context.caught);
    std::swap(origin_, context.origin);
}

void Vm::switch_thread() {
    Threads& t = *threads_;
    const Scheduler::Thread& before = t.scheduler.running();
    const Scheduler::Thread* next = t.scheduler.next();
    if (next == nullptr) {
        report_deadlock();
        return;
    }
    if (next != &before) {
        exchange(t.contexts[before.id]);
        Context& context = t.contexts[next->id];
        exchange(context);
        memory_.use_stack(next->id == Scheduler::kMain ? nullptr : &context.cells);
        if (concurrent_) {
            t.races.run(next->id);
        }
        if (before.state == Scheduler::Thread::State::Ended) {
            t.contexts.erase(before.id);
            if (before.detached) {
                t.races.drop(before.id);
                t.scheduler.forget(before.id);
            }
        }
    }
    finish_wait();
    if (!concurrent_) {
        t.slept = t.scheduler.running().time - elapsed();
    }
}

void Vm::finish_wait() {
    Threads& t = *threads_;
    Scheduler::Thread& me = t.scheduler.running();
    switch (std::exchange(me.wait, Scheduler::Wait::None)) {
        case Scheduler::Wait::None: return;
        case Scheduler::Wait::Join:
            t.races.join(me.id, me.target);
            t.scheduler.forget(me.target);
            check_alone();
            return;
        case Scheduler::Wait::Lock:
            if (me.result) {
                if (concurrent_) {
                    t.races.acquire(me.target, me.mode == Scheduler::Mode::Shared);
                }
            } else if (const auto cells = lock_at(me.target)) {
                t.scheduler.hand_over(*cells);  // those behind it may not have to wait any more
            }
            push(me.result ? 1 : 0);
            return;
        case Scheduler::Wait::Condition: push(me.result ? 1 : 0); return;
    }
}

SourceRange Vm::waiting_at(std::uint32_t id) {
    if (id == threads_->scheduler.running().id) {
        return located(pc_ - 1);
    }
    Context& context = threads_->contexts.at(id);
    exchange(context);
    const SourceRange at = located(pc_ - 1);
    exchange(context);
    return at;
}

void Vm::report_deadlock() {
    const Scheduler& scheduler = threads_->scheduler;
    std::vector<Diagnostic> notes;
    SourceRange last;
    std::uint64_t turn = 0;
    for (const auto& [id, thread] : scheduler.threads()) {
        if (thread.state != Scheduler::Thread::State::Waiting) {
            continue;
        }
        const SourceRange at = waiting_at(id);
        if (thread.turn > turn) {
            turn = thread.turn;
            last = at;
        }
        std::vector<DiagArg> what;
        if (thread.wait == Scheduler::Wait::Join) {
            what.push_back({"target", std::int64_t{thread.target}});
        } else if (thread.wait == Scheduler::Wait::Condition) {
            what.push_back({"condition", variable_at(thread.target).value_or("std::condition_variable")});
        } else if (const auto cells = lock_at(thread.target)) {
            if (const auto holder = scheduler.holder(*cells)) {
                what.push_back({"name", variable_at(thread.target).value_or(class_of(thread.mode))});
                what.push_back({"owner", std::int64_t{*holder}});
            }
        }
        notes.push_back(DiagnosticFactory::waiting_thread(at, id, std::move(what)));
    }
    fail(DiagnosticFactory::deadlock(last));
    diagnostics_.insert(diagnostics_.end(), std::make_move_iterator(notes.begin()),
                        std::make_move_iterator(notes.end()));
}

// =============================================================================
// Threads
// =============================================================================

void Vm::start_thread() {
    Threads& t = threads();
    const std::int64_t task = pop();
    const std::int64_t entry = pop();
    if (!t.scheduler.has_room() || entry <= 0 || static_cast<std::uint64_t>(entry) > program_->functions.size()) {
        push(0);
        return;
    }
    const auto function = static_cast<std::uint32_t>(entry - 1);
    const FunctionMeta& fn = program_->functions[function];
    set_concurrent(true);
    const std::uint32_t creator = t.scheduler.running().id;
    const std::uint32_t id = t.scheduler.start();
    t.races.start(creator, id);

    Context& context = t.contexts[id];
    context.origin = player_pc(pc_);
    memory_.use_stack(&context.cells);
    const auto base = memory_.push_frame(fn.frame_cells);
    memory_.use_stack(creator == Scheduler::kMain ? nullptr : &t.contexts[creator].cells);
    if (!base) {
        fault(Memory::Fault::OutOfMemory);
        return;
    }
    t.races.forget(*base, fn.frame_cells);
    if (!fn.params.empty()) {
        memory_.cell(*base + fn.params.front().offset) = task;
        memory_.set_initialized(*base + fn.params.front().offset, true);
    }
    context.frames.push_back(Frame{function, *base, 0});
    context.pc = fn.entry;
    push(id);
}

void Vm::end_thread() {
    Threads& t = *threads_;
    const std::uint32_t id = t.scheduler.running().id;
    memory_.use_stack(nullptr);
    memory_.free_stack(t.contexts.at(id).cells);
    t.races.end(id);
    t.scheduler.end();
}

std::optional<std::uint32_t> Vm::pop_object(std::uint32_t cells) {
    const std::int64_t pointer = pop();
    if (const auto f = memory_.check(pointer, cells); f != Memory::Fault::None) {
        fault(f, pointer);
        return std::nullopt;
    }
    return PackedPointer::address(pointer);
}

std::optional<Scheduler::LockCells> Vm::lock_at(std::uint32_t address) {
    if (memory_.check(PackedPointer::pack(address, address, address + 2), 2) != Memory::Fault::None) {
        return std::nullopt;
    }
    return Scheduler::LockCells{address, &memory_.cell(address), &memory_.cell(address + 1)};
}

void Vm::thread_intrinsic(Intrinsic which) {
    Threads& t = threads();
    Scheduler& scheduler = t.scheduler;
    const std::int64_t alone = elapsed();
    if (!concurrent_) {
        scheduler.running().time = t.slept + alone;
    }
    switch (which) {
        case Intrinsic::ThreadStart: start_thread(); break;
        case Intrinsic::ThreadJoin: {
            const auto id = static_cast<std::uint32_t>(pop());
            if (!scheduler.join(id)) {  // it had ended
                t.races.join(scheduler.running().id, id);
                scheduler.forget(id);
                check_alone();
            }
            break;
        }
        case Intrinsic::ThreadDetach: {
            const auto id = static_cast<std::uint32_t>(pop());
            const auto thread = scheduler.threads().find(id);
            t.detached = true;
            if (thread != scheduler.threads().end() && thread->second.state == Scheduler::Thread::State::Ended) {
                t.races.drop(id);
                scheduler.forget(id);
            } else {
                scheduler.detach(id);
            }
            break;
        }
        case Intrinsic::ThreadId: push(scheduler.running().id); break;
        case Intrinsic::ThreadNotJoined: fail(DiagnosticFactory::thread_not_joined(here())); break;
        case Intrinsic::Sleep: scheduler.sleep(pop()); break;
        case Intrinsic::Yield: scheduler.yield(); break;
        case Intrinsic::Now: push(scheduler.now()); break;
        case Intrinsic::Lock: {
            const std::int64_t limit = pop();
            const auto mode = static_cast<Scheduler::Mode>(pop());
            const auto address = pop_object(2);
            const auto cells = address ? lock_at(*address) : std::nullopt;
            if (!address || !cells) {
                break;
            }
            if (scheduler.lock(*cells, mode, limit)) {
                if (concurrent_) {
                    t.races.acquire(*address, mode == Scheduler::Mode::Shared);
                }
                push(1);
            } else if (limit == 0) {
                push(0);
            }
            break;  // if it waits, finish_wait() gives the result
        }
        case Intrinsic::Unlock: {
            const auto mode = static_cast<Scheduler::Mode>(pop());
            const auto address = pop_object(2);
            const auto cells = address ? lock_at(*address) : std::nullopt;
            if (!address || !cells) {
                break;
            }
            if (concurrent_) {
                t.races.release(*address, mode == Scheduler::Mode::Shared ? RaceDetector::Release::Readers
                                                                          : RaceDetector::Release::Replace);
            }
            if (!scheduler.unlock(*cells, mode)) {
                fail(DiagnosticFactory::undefined_behavior(DiagCode::MutexNotOwned, here()));
            }
            break;
        }
        case Intrinsic::Wait: {
            const std::int64_t limit = pop();
            if (const auto address = pop_object(1)) {
                scheduler.wait(*address, limit);
            }
            break;
        }
        case Intrinsic::Notify: {
            const bool all = pop() != 0;
            if (const auto address = pop_object(1)) {
                scheduler.notify(*address, all);
            }
            break;
        }
        case Intrinsic::AtomicBegin: {
            const auto order = static_cast<MemoryOrder>(pop());
            const auto operation = static_cast<AtomicOperation>(pop());
            const auto address = pop_object(1);
            if (!address || !concurrent_) {
                break;
            }
            t.atomic = true;
            if (operation == AtomicOperation::Load) {
                scheduler.spin(*address);
            }
            if (operation != AtomicOperation::Store && acquires(order)) {
                t.races.acquire(*address);
            }
            if (operation != AtomicOperation::Load && releases(order)) {
                t.races.release(*address, operation == AtomicOperation::Store ? RaceDetector::Release::Replace
                                                                              : RaceDetector::Release::Join);
            } else if (operation == AtomicOperation::Store) {
                t.races.unpublish(*address);  // whoever reads this value learns nothing else
            }
            break;
        }
        case Intrinsic::AtomicEnd: t.atomic = false; break;
        default: break;
    }
    if (!concurrent_) {
        t.slept = scheduler.running().time - alone;
        watched_ = true;  // it may have stopped: after_step() sees to it
    }
}

// =============================================================================
// Data races
// =============================================================================

void Vm::track(const Instruction& ins) {
    if (threads_->atomic) {
        return;
    }
    const std::uint32_t base = frames_.back().base;
    const auto top = [this](std::size_t n) { return stack_.size() > n ? stack_[stack_.size() - 1 - n] : 0; };
    switch (ins.op) {
        case OpCode::LoadLocal: track_cells(base + ins.operand, 1, false); return;
        case OpCode::LoadGlobal: track_cells(memory_.globals_address(ins.operand), 1, false); return;
        case OpCode::StoreLocal: track_cells(base + ins.operand, 1, true); return;
        case OpCode::StoreGlobal: track_cells(memory_.globals_address(ins.operand), 1, true); return;
        case OpCode::Increment:
            track_cells((ins.reserved & 2U) != 0 ? memory_.globals_address(ins.operand) : base + ins.operand, 1, true);
            return;
        case OpCode::Load: track(top(0), 1, false); return;
        case OpCode::Store:
        case OpCode::StoreKeep: track(top(1), 1, true); return;
        case OpCode::Uninit:
        case OpCode::Zero: track(top(0), ins.wide(), true); return;
        case OpCode::Copy:
            track(top(0), ins.wide(), false);
            track(top(1), ins.wide(), true);
            return;
        case OpCode::PtrOffset:
            if (ins.wide() != 0) {  // where a virtual base is, is read from the object
                track(top(0), 1, false);
            }
            return;
        case OpCode::DynamicCast:
            if (top(0) != 0) {
                track(top(0), 1, false);
            }
            return;
        case OpCode::CallVirtual: track(top(ins.argc - std::size_t{1}), 1, false); return;
        case OpCode::Call: {
            const auto& params = program_->functions[ins.operand].params;
            for (std::size_t i = 0; i < params.size() && i < ins.argc; ++i) {
                if (params[i].copy_block) {
                    track(top(ins.argc - 1 - i), params[i].cells, false);
                }
            }
            return;
        }
        case OpCode::InitHeaders:
            for (const std::uint32_t offset : program_->records.at(ins.operand).header_offsets) {
                const std::int64_t p = top(0);
                track(p == 0 ? 0 : PackedPointer::with_address(p, PackedPointer::address(p) + offset), 1, true);
            }
            return;
        case OpCode::Delete: {
            const std::uint32_t address = PackedPointer::begin(top(0));
            if (const auto cells = memory_.block_cells(address)) {
                track_cells(address, *cells, true);  // nobody can use it from now on
            }
            return;
        }
        default: return;
    }
}

void Vm::track(std::int64_t pointer, std::uint32_t cells, bool write) {
    if (pointer != 0 && memory_.check(pointer, std::max<std::uint32_t>(1, cells)) == Memory::Fault::None) {
        track_cells(PackedPointer::address(pointer), cells, write);
    }
}

void Vm::track_cells(std::uint32_t address, std::uint32_t cells, bool write) {
    if (status_ != RunStatus::Running) {
        return;  // it has already found one
    }
    RaceDetector& races = threads_->races;
    const std::size_t at = player_pc(pc_);
    for (std::uint32_t cell = address; cell < address + cells; ++cell) {
        const auto race = write ? races.write(cell, static_cast<std::uint32_t>(at))
                                : races.read(cell, static_cast<std::uint32_t>(at));
        if (race) {
            fail(DiagnosticFactory::data_race(program_->locations[at], variable_at(cell),
                                              threads_->scheduler.running().id, race->thread));
            diagnostics_.push_back(DiagnosticFactory::racing_access(program_->locations[race->pc], race->thread));
            return;
        }
    }
}

}  // namespace cppi::detail
