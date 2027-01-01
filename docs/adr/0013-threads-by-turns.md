# 0013. Threads that take turns on one machine

**Status:** Accepted

## Context

`std::thread`, `std::mutex` and what goes with them are C++ since C++11, and what people find hardest about them is that a wrong program often works: a data race may lose one update in a million, or none on the computer where the program was written. cppi exists to explain what goes wrong ([ADR 0009](0009-undefined-behavior-as-a-mechanic.md)).

Running the program's threads on real ones was the first option. It does not fit:

- A game needs the same solution to have the same result and the same cost every time, and real threads change the order in each run.
- `Execution::step()` runs one instruction, and the game animates the program tick by tick from its own thread. Host functions (`move`, `harvest`) would suddenly be called from several.
- WebAssembly has no threads unless the page that serves it asks for them with special headers.
- A data race in the program would be a data race in cppi.

## Decision

**The virtual machine runs every thread, by turns, on the thread that calls `run()` or `step()`.** Each one has its own frames and its own segment of the stack; the heap and the globals are common.

- **`Scheduler` gives the turns by time, not by chance.** Each thread has a clock. An instruction of the player's moves it 100 ns, a `sleep_for` moves it what it says, and the turn goes to the thread whose clock is furthest behind, for 25 instructions at most. So threads advance side by side, `sleep_for(200ms)` lasts 200 ms for the program and nothing for who waits, and every run is the same.
- **A turn only ends before an instruction of the player's.** What the library does in one call happens at once, so a wait that first gives its lock back needs nothing special.
- **`RaceDetector` looks for data races with vector clocks** (the FastTrack algorithm): it knows which accesses are in order because of a start, a `join`, a lock or an atomic, and reports two that are not (E0514 `data-race`, with the other access in a note). It does not depend on the turns: a race is found in the first run where both accesses happen. Memory orders count, so a `memory_order_relaxed` flag does not protect the data that it announces.
- **A deadlock is explained**: when every thread waits and no clock can wake any, the program stops with E0409 `deadlock` and a note for each thread with what it waits for and who has it.
- A thread that nobody joined (E0411) and a mutex unlocked by another thread (E0516) stop the program too. An exception that leaves its thread is E0404, as one that leaves `main`.
- **The library is C++ again** (`src/library/Concurrency.cpp`): `std::thread`, the mutexes, the locks, `std::condition_variable`, the atomics, semaphores, `std::latch`, `std::barrier`, `std::jthread` and `<chrono>`, on a few intrinsics that start, join, lock, wait and notify. It is large, so it is parsed and bound only for the programs that name something of it.
- All the threads spend from the same budget. What the library does costs nothing, as always.

## Consequences

- Programs with threads are as repeatable as the others: the same output, the same cost and the same diagnostics in Linux, Windows, a phone or a browser.
- They do not run faster, and `hardware_concurrency()` is a fixed 4. cppi teaches what threads do, not how much they speed up.
- A mistake that needs an unlucky order may not show its effect, although races are found anyway. A deadlock is only found if the turns lead to it.
- Games need no change: host functions are still called from their own thread, one at a time.
- A program with one thread pays nothing: nothing is watched until the second one starts.
- `std::async`, `std::future` and `std::promise` are not there yet, nor is `thread_local`.
