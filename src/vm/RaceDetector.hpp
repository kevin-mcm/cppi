#pragma once

/// @file RaceDetector.hpp
/// @brief Finds data races: two threads that use the same memory at once, one of them to change it.
///
/// Two accesses race when nothing puts them in order: not the start of a thread,
/// nor a join(), nor a lock, nor an atomic. Each thread carries a vector clock
/// that says how much of the life of every other thread comes before it, and each
/// cell remembers its last write and the reads since then (the FastTrack
/// algorithm). So a race is found in the first run where both accesses happen,
/// whatever the turns were.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

namespace cppi::detail {

/// Keeps the order between the threads, and who used each cell last.
class RaceDetector {
public:
    /// A use of a cell.
    struct Access {
        std::uint32_t epoch = 0;   ///< how far its thread was in its life; 0: no access
        std::uint32_t slot = 0;    ///< place of its thread in the clocks
        std::uint32_t thread = 0;  ///< id of its thread
        std::uint32_t pc = 0;      ///< the player's instruction
    };
    /// What a thread publishes with a lock or an atomic.
    enum class Release : std::uint8_t {
        Replace,  ///< what was there no longer counts: a store, or a lock that one thread had
        Join,     ///< it adds to what was there: an operation that reads and writes
        Readers,  ///< only who writes next has to wait for it: a shared lock
    };

    /// Forgets everything; `main` is the only thread.
    void reset(std::uint32_t main);

    // --- Threads ----------------------------------------------------------------
    /// `thread` starts: it comes after all that `creator` did.
    void start(std::uint32_t creator, std::uint32_t thread);
    /// `thread` ends.
    void end(std::uint32_t thread);
    /// `thread` has joined `ended`: it comes after all that it did.
    void join(std::uint32_t thread, std::uint32_t ended);
    /// Nobody will join `ended`.
    void drop(std::uint32_t ended) { threads_.erase(ended); }
    /// The accesses from now on are of `thread`.
    void run(std::uint32_t thread) { running_ = &threads_.at(thread); }

    // --- Order ------------------------------------------------------------------
    /// The running thread comes after what was published at `address`; a `reader`
    /// does not come after the other readers.
    void acquire(std::uint32_t address, bool reader = false);
    /// The running thread publishes at `address` all that it did.
    void release(std::uint32_t address, Release how);
    /// What was published at `address` no longer counts.
    void unpublish(std::uint32_t address) { published_.erase(address); }

    // --- Accesses ---------------------------------------------------------------
    /// The running thread reads a cell; returns the access that races with this one, if any.
    [[nodiscard]] std::optional<Access> read(std::uint32_t address, std::uint32_t pc);
    /// The running thread writes a cell; returns the access that races with this one, if any.
    [[nodiscard]] std::optional<Access> write(std::uint32_t address, std::uint32_t pc);
    /// Cells that belong to a new object: what was there before does not count.
    void forget(std::uint32_t address, std::uint32_t cells);

private:
    /// For each slot, how much of the life of its thread comes before.
    using Clock = std::vector<std::uint32_t>;
    /// A thread.
    struct Thread {
        /// Its id.
        std::uint32_t id = 0;
        /// Its place in the clocks.
        std::uint32_t slot = 0;
        /// What comes before its next instruction.
        Clock clock;
    };
    /// What the threads published at an address.
    struct Published {
        Clock writers;  ///< locks of one thread, and atomics
        Clock readers;  ///< shared locks
    };
    /// The last accesses to a cell.
    struct Cell {
        Access write;
        Access read;  ///< slot kMany: several at once, in readers_
    };
    /// Cells whose history is kept together.
    static constexpr std::uint32_t kPageCells = 1024;
    using Page = std::array<Cell, kPageCells>;
    /// Slot of Cell::read when several threads read the cell at once.
    static constexpr std::uint32_t kMany = 0xFFFFFFFF;

    /// Makes `into` cover all that `from` covers.
    static void merge(Clock& into, const Clock& from);
    /// True if `access` comes before the next instruction of the running thread.
    [[nodiscard]] bool before(const Access& access) const noexcept {
        return access.slot < running_->clock.size() && access.epoch <= running_->clock[access.slot];
    }
    /// The running thread goes into the next part of its life: what it does from now on is not published.
    void advance() noexcept { ++running_->clock[running_->slot]; }
    /// An access of the running thread.
    [[nodiscard]] Access access(std::uint32_t pc) const noexcept {
        return Access{running_->clock[running_->slot], running_->slot, running_->id, pc};
    }
    /// The history of the cell at `address`.
    [[nodiscard]] Cell& cell(std::uint32_t address);

    /// Every thread that has not been joined, by id.
    std::map<std::uint32_t, Thread> threads_;
    /// Whose accesses these are.
    Thread* running_ = nullptr;
    /// Last epoch of the thread that had each slot last.
    std::vector<std::uint32_t> last_epoch_;
    /// Slots of threads that ended.
    std::vector<std::uint32_t> free_slots_;
    /// What each lock and atomic publishes, by address.
    std::map<std::uint32_t, Published> published_;
    /// History of the memory, by page; null where nothing has been used.
    std::vector<std::unique_ptr<Page>> pages_;
    /// The reads of the cells that several threads read at once, by address.
    std::unordered_map<std::uint32_t, std::vector<Access>> readers_;
};

}  // namespace cppi::detail
