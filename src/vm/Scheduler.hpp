#pragma once

/// @file Scheduler.hpp
/// @brief The program's threads: their clocks, what they wait for and whose turn it is.
///
/// The virtual machine runs the threads by turns, on a single real thread. Each
/// one has its own clock, which its instructions and its sleeps move forward, and
/// the turn goes to the one that is furthest behind. So they advance side by side,
/// a sleep lasts what it says without anybody waiting for it, and a program does
/// the same every time it runs.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <vector>

namespace cppi::detail {

/// Decides which thread runs, and keeps the queues of the locks and the condition variables.
class Scheduler {
public:
    /// Id of the main thread.
    static constexpr std::uint32_t kMain = 1;
    /// Time that an instruction of the program takes, in nanoseconds.
    static constexpr std::int64_t kInstruction = 100;
    /// How far ahead of the others the running thread can get before its turn ends.
    static constexpr std::int64_t kSlice = 25 * kInstruction;
    /// Threads that can be alive at once.
    static constexpr std::size_t kMaxThreads = 1000;
    /// A moment that never comes.
    static constexpr std::int64_t kNever = std::numeric_limits<std::int64_t>::max();

    /// What a thread can wait for.
    enum class Wait : std::uint8_t { None, Join, Lock, Condition };
    /// How a lock is taken: by one thread, by one thread several times, or by all those that only read.
    enum class Mode : std::uint8_t { Exclusive, Recursive, Shared };

    /// A thread of the program.
    struct Thread {
        /// Whether it can run.
        enum class State : std::uint8_t { Ready, Waiting, Ended };

        /// Its number: 1 is main, and the others follow in the order they start.
        std::uint32_t id = kMain;
        /// Whether it can run.
        State state = State::Ready;
        /// Its clock, in nanoseconds since the program started.
        std::int64_t time = 0;
        /// What it waits for, or what it waited for until the virtual machine has seen the result.
        Wait wait = Wait::None;
        /// Lock: how it wants it.
        Mode mode = Mode::Exclusive;
        /// Lock and Condition: the address of the object. Join: the id of the thread.
        std::uint32_t target = 0;
        /// When it stops waiting.
        std::int64_t deadline = kNever;
        /// Its place in the queue.
        std::uint64_t turn = 0;
        /// False if the time ran out before what it waited for.
        bool result = false;
        /// Nobody will join it.
        bool detached = false;
        /// Addresses of the locks that it shares with other readers.
        std::vector<std::uint32_t> shared;
        /// Times in a row that it asked for something without getting it.
        std::uint32_t spins = 0;
        /// Its clock the last time that it did.
        std::int64_t last_spin = 0;
        /// The last thing that it asked for.
        std::uint32_t asked = 0;
    };

    /// The state of a lock, which lives in the program's object.
    struct LockCells {
        /// Where the object is.
        std::uint32_t address = 0;
        /// The thread that has it; 0: none, or readers.
        std::int64_t* owner = nullptr;
        /// Times that its owner took it; less than 0: how many readers have it.
        std::int64_t* depth = nullptr;
    };

    /// Starts with the main thread, running.
    Scheduler();
    ~Scheduler() = default;
    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;
    Scheduler(Scheduler&&) = delete;
    Scheduler& operator=(Scheduler&&) = delete;

    // --- Threads --------------------------------------------------------------
    /// The thread whose turn it is.
    [[nodiscard]] Thread& running() noexcept { return *running_; }
    /// The thread whose turn it is.
    [[nodiscard]] const Thread& running() const noexcept { return *running_; }
    /// Every thread that has not ended, or that nobody has joined yet.
    [[nodiscard]] const std::map<std::uint32_t, Thread>& threads() const noexcept { return threads_; }
    /// True if another thread can start.
    [[nodiscard]] bool has_room() const noexcept { return alive_ < kMaxThreads; }
    /// Starts a thread and returns its id. It can run from now on.
    std::uint32_t start();
    /// The running thread has ended.
    void end();
    /// The running thread waits until `id` ends. False if it already had: nothing to wait for.
    bool join(std::uint32_t id);
    /// Nobody will join `id`.
    void detach(std::uint32_t id);
    /// Forgets a thread that ended, once somebody has joined it.
    void forget(std::uint32_t id) { threads_.erase(id); }

    // --- Turns ------------------------------------------------------------------
    /// The running thread executed an instruction.
    void tick() noexcept { running_->time += kInstruction; }
    /// True if the running thread has to leave its turn to another.
    [[nodiscard]] bool turn_over() const noexcept {
        return running_->time > limit_ || running_->state != Thread::State::Ready;
    }
    /// Gives the turn to the thread that is furthest behind; nullptr if all of them
    /// wait for something that nobody can do any more.
    Thread* next();

    // --- Time -------------------------------------------------------------------
    /// The time for the running thread. It never goes back, whoever asks.
    std::int64_t now();
    /// Moves the clock of the running thread `time` forward.
    void sleep(std::int64_t time);
    /// The running thread lets the others go first.
    void yield();
    /// The running thread asked for something that it has to ask for again. If it goes on
    /// and on, its clock jumps forward: waiting like that is not worth an instruction each time.
    /// `what` tells apart the things it can ask for: asking for another one is not waiting.
    void spin(std::uint32_t what = 0);

    // --- Locks and condition variables --------------------------------------------
    /// The running thread takes a lock, or waits for it up to `limit` (0: it only
    /// tries; less than 0: as long as it takes). True if it already has it.
    bool lock(const LockCells& cells, Mode mode, std::int64_t limit);
    /// The running thread gives a lock back. False if it did not have it.
    bool unlock(const LockCells& cells, Mode mode);
    /// Gives a lock to those that wait for it and can have it now.
    void hand_over(const LockCells& cells);
    /// The running thread waits until the condition variable at `address` is notified.
    void wait(std::uint32_t address, std::int64_t limit);
    /// Wakes up the first thread, or all of them, that waits at `address`.
    void notify(std::uint32_t address, bool all);
    /// Who has a lock: its owner, or one of its readers.
    [[nodiscard]] std::optional<std::uint32_t> holder(const LockCells& cells) const;

private:
    /// The running thread stops until someone wakes it up, or `limit` passes.
    void block(Wait wait, std::uint32_t target, std::int64_t limit);
    /// `thread` stops waiting: it got what it wanted.
    void wake(Thread& thread);
    /// The thread that has waited longest for `target`.
    [[nodiscard]] Thread* first_waiting(Wait wait, std::uint32_t target);
    /// Takes a lock if it is free for `thread`. `first`: nobody that waits goes before it.
    bool take(Thread& thread, const LockCells& cells, Mode mode, bool first);

    /// The threads, by id.
    std::map<std::uint32_t, Thread> threads_;
    /// Whose turn it is.
    Thread* running_;
    /// Threads that have not ended.
    std::size_t alive_ = 1;
    /// Id of the next thread.
    std::uint32_t next_id_ = kMain + 1;
    /// The running thread's turn ends when its clock passes this.
    std::int64_t limit_ = kNever;
    /// The latest time that a thread has been told.
    std::int64_t clock_ = 0;
    /// Last place given in a queue.
    std::uint64_t turns_ = 0;
};

}  // namespace cppi::detail
