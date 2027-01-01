/// @file ConcurrencyTest.cpp
/// @brief Programs with several threads: std::thread, locks, notifications and atomics.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramRunner.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace cppi_test;
using cppi::DiagCode;
using cppi::Severity;
using cppi::Standard;

namespace {

const cppi::Options kCpp11 = standard(Standard::Cpp11);
const cppi::Options kCpp17 = standard(Standard::Cpp17);
const cppi::Options kCpp20 = standard(Standard::Cpp20);

/// The value of an argument of a diagnostic, or "-".
std::string arg(const cppi::Diagnostic& d, std::string_view name) {
    return d.arg(name) != nullptr ? d.arg_text(name) : "-";
}

/// The error a program stops with, and the notes after it, as "code line" each.
std::vector<std::string> stops(std::string_view source, cppi::Options options = kCpp11) {
    const auto r = run(source, options);
    SCOPED_TRACE(::testing::Message() << "program: " << source);
    for (const auto& d : r.compiled.diagnostics) {
        ADD_FAILURE() << cppi::to_debug_string(d);
    }
    EXPECT_EQ(r.result.status, cppi::RunStatus::RuntimeError) << "output: " << r.result.output;
    std::vector<std::string> out;
    for (const auto& d : r.result.diagnostics) {
        out.push_back(std::string(cppi::diag_key(d.code)) + " " + std::to_string(d.range.begin.line));
    }
    return out;
}

using Lines = std::vector<std::string>;

}  // namespace

// =============================================================================
// std::thread
// =============================================================================

TEST(Concurrency, AThreadRunsAFunction) {
    EXPECT_EQ(printed(R"(#include <iostream>
        #include <thread>
        void work() { std::cout << "work\n"; }
        int main() {
            std::thread t(work);
            t.join();
            std::cout << "done\n";
        })",
                      kCpp11),
              "work\ndone\n");
}

TEST(Concurrency, MainGoesOnWhileTheOthersRun) {
    EXPECT_EQ(printed(R"(#include <thread>
        int main() {
            std::thread t([] { std::cout << "thread\n"; });
            std::cout << "main\n";
            t.join();
        })",
                      kCpp11),
              "main\nthread\n");
}

TEST(Concurrency, AThreadTakesArguments) {
    // Copied, as in C++: changing them in the thread changes nothing outside.
    EXPECT_EQ(printed(R"(#include <thread>
        void show(int n, std::string word, double x) { n += 1; std::cout << n << word << x << " "; }
        void own(std::unique_ptr<int> p) { std::cout << *p << " "; }
        struct Worker { int times; void operator()(int a, int b) { std::cout << times * (a + b) << " "; } };
        int main() {
            int n = 4;
            std::thread a(show, n, "!", 2.5);
            a.join();
            std::thread b{own, std::make_unique<int>(8)};
            b.join();
            std::thread c(Worker{10}, 1, 2);
            c.join();
            std::thread d([n](int k) { std::cout << n * k << " "; }, 3);
            d.join();
            std::cout << n;
        })",
                      standard(Standard::Cpp14)),
              "5!2.5 8 30 12 4");
}

TEST(Concurrency, StdRefPassesAReference) {
    EXPECT_EQ(printed(R"(#include <functional>
        #include <thread>
        void add(int& total, const std::string& name) { total += 5; std::cout << name << " "; }
        int main() {
            int total = 1;
            std::string name = "ana";
            std::thread t(add, std::ref(total), std::cref(name));
            t.join();
            std::reference_wrapper<int> r = std::ref(total);
            r.get() += 10;
            int& same = r;
            ++same;
            std::cout << total;
        })",
                      kCpp11),
              "ana 17");
    // Without std::ref, a thread has nothing that it could change.
    EXPECT_EQ(compile_error(R"(#include <thread>
        void add(int& total) { total += 5; }
        int main() {
            int total = 1;
            std::thread t(add, total);
            t.join();
        })",
                            kCpp11),
              DiagCode::ReferenceNeedsLvalue);
}

TEST(Concurrency, ThreadsInAVector) {
    EXPECT_EQ(printed(R"(#include <thread>
        #include <vector>
        void square(int i, std::vector<int>& results) { results[i] = i * i; }
        int main() {
            std::vector<int> results(4);
            std::vector<std::thread> threads;
            for (int i = 0; i < 3; ++i) {
                threads.emplace_back(square, i, std::ref(results));
            }
            threads.push_back(std::thread([&results] { results[3] = 9; }));
            for (auto& t : threads) t.join();
            for (int r : results) std::cout << r << " ";
            std::cout << threads.size();
            std::vector<std::thread> more(2);
            for (int i = 0; i < 2; ++i) more[i] = std::thread([i] { std::cout << " t" << i; });
            for (std::thread& t : more) t.join();
        })",
                      kCpp11),
              "0 1 4 9 4 t0 t1");
}

TEST(Concurrency, AThreadObjectCanBeEmptyOrMoved) {
    EXPECT_EQ(printed(R"(#include <thread>
        void nothing() {}
        std::thread make() { return std::thread(nothing); }
        int main() {
            std::thread empty;
            std::cout << empty.joinable();
            std::thread a = make();
            std::cout << a.joinable();
            std::thread b = std::move(a);
            std::cout << a.joinable() << b.joinable();
            empty = std::move(b);
            std::cout << b.joinable() << empty.joinable();
            a.swap(empty);
            std::cout << a.joinable() << empty.joinable();
            a.join();
            std::cout << a.joinable() << " " << (std::thread::hardware_concurrency() > 0);
        })",
                      kCpp11),
              "010101100 1");
    EXPECT_EQ(
        compile_error("#include <thread>\nvoid f() {}\nint main() { std::thread a(f); std::thread b = a; }", kCpp11),
        DiagCode::DeletedFunction);
}

TEST(Concurrency, EachThreadHasItsId) {
    EXPECT_EQ(printed(R"(#include <thread>
        int main() {
            std::thread::id me = std::this_thread::get_id();
            std::thread::id other;
            std::cout << (me == std::this_thread::get_id()) << (me == other) << (me != other);
            std::thread t([&] { other = std::this_thread::get_id(); });
            std::thread::id id = t.get_id();
            t.join();
            std::cout << (id == other) << (t.get_id() == std::thread::id()) << " " << me << " " << other;
        })",
                      kCpp11),
              "10111 1 2");
}

TEST(Concurrency, JoiningTwiceThrows) {
    EXPECT_EQ(printed(R"(#include <system_error>
        #include <thread>
        int main() {
            std::thread t([] {});
            t.join();
            try { t.join(); } catch (const std::system_error& e) { std::cout << e.what(); }
            try { t.detach(); } catch (const std::exception& e) { std::cout << "!"; }
        })",
                      kCpp11),
              "Invalid argument!");
}

TEST(Concurrency, TheProgramEndsWithMain) {
    // A detached thread stops wherever it is, and what it had is not a leak.
    EXPECT_EQ(printed(R"(#include <thread>
        int main() {
            std::thread t([] { std::vector<int> v(100); while (true) { v[0] += 1; } });
            t.detach();
            std::cout << t.joinable() << " bye";
        })",
                      kCpp11),
              "0 bye");
}

TEST(Concurrency, EveryThreadMustBeJoined) {
    EXPECT_EQ(stops(R"(#include <thread>
int main() {
    std::thread t([] {});
    std::cout << "forgotten";
})"),
              Lines{"thread-not-joined 3"});
    EXPECT_EQ(stops(R"(#include <thread>
int main() {
    std::thread t([] {});
    t = std::thread([] {});
    t.join();
})"),
              Lines{"thread-not-joined 4"});
}

TEST(Concurrency, AnExceptionCannotLeaveItsThread) {
    EXPECT_EQ(stops(R"(#include <stdexcept>
#include <thread>
int main() {
    try {
        std::thread t([] {
            throw std::runtime_error("oops");
        });
        t.join();
    } catch (...) {
    }
})"),
              Lines{"uncaught-exception 6"});
    EXPECT_EQ(printed(R"(#include <thread>
        int main() {
            std::thread t([] { try { throw 5; } catch (int n) { std::cout << n; } });
            try { throw 6; } catch (int n) { t.join(); std::cout << n; }
        })",
                      kCpp11),
              "56");
}

TEST(Concurrency, ThreadsTakeTurns) {
    // The same way in every run: a program always gives the same result.
    const std::string source = R"(#include <thread>
        void spell(char name) { for (int i = 0; i < 200; ++i) std::cout << name; }
        int main() {
            std::thread a(spell, 'a');
            std::thread b(spell, 'b');
            a.join();
            b.join();
        })";
    const std::string first = printed(source, kCpp11);
    EXPECT_EQ(first, printed(source, kCpp11));
    EXPECT_EQ(std::count(first.begin(), first.end(), 'a'), 200);
    EXPECT_EQ(std::count(first.begin(), first.end(), 'b'), 200);
    int changes = 0;
    for (std::size_t i = 1; i < first.size(); ++i) {
        changes += first[i] != first[i - 1] ? 1 : 0;
    }
    EXPECT_GT(changes, 5) << first;
}

TEST(Concurrency, ManyThreadsEachWithItsStack) {
    EXPECT_EQ(printed(R"(#include <thread>
        #include <vector>
        int depth(int n) { int here[20] = {}; here[3] = n; return n == 0 ? 0 : 1 + depth(n - 1) + here[4]; }
        int main() {
            std::vector<int> found(100);
            std::vector<std::thread> threads;
            for (int i = 0; i < 100; ++i) {
                threads.emplace_back([i, &found] { found[i] = depth(i); });
            }
            for (auto& t : threads) t.join();
            int total = 0;
            for (int d : found) total += d;
            std::cout << total << " ";
            std::thread deep([] { std::cout << depth(900) << " "; });
            deep.join();
            for (int i = 0; i < 1500; ++i) { std::thread t([&total] { ++total; }); t.join(); }
            std::cout << total;
        })",
                      kCpp11),
              "4950 900 6450");
}

TEST(Concurrency, ThreadsShareTheBudget) {
    cppi::RunOptions options;
    options.budget = 2000;
    const auto r =
        run("#include <thread>\nint main() { std::thread t([] { while (true) {} }); t.join(); }", kCpp11, options);
    EXPECT_EQ(r.result.status, cppi::RunStatus::BudgetExhausted);
    EXPECT_EQ(r.result.operations, 2000U);
}

TEST(Concurrency, ThreadsCanUseTheHost) {
    EXPECT_EQ(output(R"(#include <thread>
        int main() {
            std::thread t([] { move(East); });
            t.join();
            harvest();
        })",
                     kCpp11),
              (Calls{"move(East)", "harvest()"}));
}

// =============================================================================
// Time
// =============================================================================

TEST(Concurrency, SleepingThreadsWakeInOrder) {
    // The time is not real: nobody waits for it, and it is the same in every run.
    EXPECT_EQ(printed(R"(#include <chrono>
        #include <thread>
        void later(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); std::cout << ms << " "; }
        int main() {
            std::thread a(later, 300), b(later, 100), c(later, 200);
            std::this_thread::sleep_for(std::chrono::seconds(1));
            std::cout << "main ";
            a.join(); b.join(); c.join();
        })",
                      kCpp11),
              "100 200 300 main ");
}

TEST(Concurrency, TheClockMeasuresWhatThreadsWait) {
    EXPECT_EQ(printed(R"(#include <chrono>
        #include <thread>
        int main() {
            using namespace std::chrono_literals;
            auto start = std::chrono::steady_clock::now();
            std::thread a([] { std::this_thread::sleep_for(200ms); });
            std::thread b([] { std::this_thread::sleep_for(0.3s); });
            a.join();
            b.join();
            auto end = std::chrono::steady_clock::now();
            auto passed = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
            std::cout << passed.count() << (end > start);
        })",
                      standard(Standard::Cpp14)),
              "3001");
}

TEST(Concurrency, Durations) {
    EXPECT_EQ(printed(R"(#include <chrono>
        int main() {
            using namespace std::chrono;
            milliseconds m(1500);
            std::cout << m.count() << " " << duration_cast<seconds>(m).count() << " ";
            milliseconds two = seconds(2);
            std::cout << two.count() << " " << (two + m).count() << " " << (seconds(2) + milliseconds(5)).count() << " ";
            std::cout << (two > m) << (two == seconds(2)) << (two < m) << " ";
            duration<double> exact = m;
            std::cout << exact.count() << " " << minutes(2).count() << " " << seconds(hours(1)).count() << " ";
            m += milliseconds(10);
            std::cout << m.count() << " " << (m * 2).count();
        })",
                      kCpp11),
              "1500 1 2000 3500 2005 110 1.5 2 3600 1510 3020");
}

TEST(Concurrency, EachLiteralOfTimeHasItsUnit) {
    EXPECT_EQ(printed(R"(#include <chrono>
        using namespace std::chrono_literals;
        int main() {
            std::cout << (1h == 60min) << (1min == 60s) << (1s == 1000ms) << (1ms == 1000us) << (1us == 1000ns);
            std::cout << (1'000us == 1ms) << (0.5s == 500ms) << (1.5us == 1500ns) << (1e3us == 1ms);
            std::cout << " " << std::chrono::nanoseconds(3us).count();
        })",
                      standard(Standard::Cpp14)),
              "111111111 3000");
}

TEST(Concurrency, LiteralsOfTimeAndTextGoTogether) {
    const auto cpp14 = standard(Standard::Cpp14);
    const std::string uses = "std::cout << (2s).count() << \"hen\"s.size();\n}";
    EXPECT_EQ(printed("int main() {\nusing namespace std::literals;\n" + uses, cpp14), "23");
    EXPECT_EQ(printed("using namespace std;\nint main() {\n" + uses, cpp14), "23");
    EXPECT_EQ(
        printed("using namespace std::string_literals;\nusing namespace std::chrono_literals;\nint main() {\n" + uses,
                cpp14),
        "23");
    EXPECT_EQ(
        printed("using namespace std::string_literals;\nint main() {\nusing namespace std::chrono_literals;\n" + uses,
                cpp14),
        "23");
}

// =============================================================================
// Locks
// =============================================================================

TEST(Concurrency, AMutexProtectsWhatThreadsShare) {
    EXPECT_EQ(printed(R"(#include <mutex>
        #include <thread>
        std::mutex m;
        int counter = 0;
        void add() {
            for (int i = 0; i < 300; ++i) {
                std::lock_guard<std::mutex> lock(m);
                ++counter;
            }
        }
        int main() {
            std::thread a(add), b(add);
            a.join();
            b.join();
            std::cout << counter;
        })",
                      kCpp11),
              "600");
}

TEST(Concurrency, LockingByHand) {
    EXPECT_EQ(printed(R"(#include <mutex>
        #include <thread>
        int main() {
            std::mutex m;
            m.lock();
            std::thread t([&m] {
                std::cout << m.try_lock();
                m.lock();
                std::cout << "mine ";
                m.unlock();
            });
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            std::cout << "main ";
            m.unlock();
            t.join();
            std::cout << m.try_lock();
            m.unlock();
        })",
                      kCpp11),
              "0main mine 1");
}

TEST(Concurrency, UniqueLockCanBeReleasedAndTakenAgain) {
    EXPECT_EQ(printed(R"(#include <mutex>
        int main() {
            std::mutex m;
            std::unique_lock<std::mutex> lock(m);
            std::cout << lock.owns_lock() << m.try_lock();
            lock.unlock();
            std::cout << lock.owns_lock() << m.try_lock();
            m.unlock();
            lock.lock();
            std::unique_lock<std::mutex> moved = std::move(lock);
            std::cout << lock.owns_lock() << moved.owns_lock();
            std::unique_lock<std::mutex> later(m, std::defer_lock);
            std::cout << later.owns_lock() << later.try_lock();
            moved.unlock();
            std::unique_lock<std::mutex> tried(m, std::try_to_lock);
            if (tried) std::cout << "!";
            try { tried.lock(); } catch (const std::system_error& e) { std::cout << e.what(); }
        })",
                      kCpp11),
              "10010100!Resource deadlock avoided");
}

TEST(Concurrency, TheLockFindsTheTypeOfItsMutex) {
    // Class template argument deduction, since C++17.
    EXPECT_EQ(printed(R"(#include <mutex>
        #include <thread>
        std::mutex a, b;
        int money = 100;
        void move_money(int n) {
            for (int i = 0; i < 50; ++i) {
                std::scoped_lock both(a, b);
                money += n;
            }
        }
        int main() {
            std::thread x(move_money, 1), y(move_money, -1);
            x.join(); y.join();
            std::lock_guard guard(a);
            std::unique_lock lock(b);
            std::cout << money << lock.owns_lock();
        })",
                      kCpp17),
              "1001");
}

TEST(Concurrency, ARecursiveMutexCanBeLockedAgain) {
    EXPECT_EQ(printed(R"(#include <mutex>
        #include <thread>
        std::recursive_mutex m;
        int down(int n) { std::lock_guard<std::recursive_mutex> lock(m); return n == 0 ? 0 : 1 + down(n - 1); }
        int main() {
            std::cout << down(5);
            std::lock_guard<std::recursive_mutex> lock(m);
            std::thread t([] { std::cout << m.try_lock(); });
            t.join();
        })",
                      kCpp11),
              "50");
}

TEST(Concurrency, ASharedMutexLetsReadersIn) {
    EXPECT_EQ(printed(R"(#include <mutex>
        #include <shared_mutex>
        #include <thread>
        std::shared_mutex m;
        int value = 0;
        int main() {
            std::thread writer([] { std::unique_lock<std::shared_mutex> lock(m); value = 7; });
            writer.join();
            std::shared_lock<std::shared_mutex> mine(m);
            std::thread reader([] {
                std::shared_lock<std::shared_mutex> lock(m);
                std::cout << value << m.try_lock();
            });
            reader.join();
            mine.unlock();
            std::cout << m.try_lock();
            m.unlock();
        })",
                      kCpp17),
              "701");
}

TEST(Concurrency, CallOnceRunsOnce) {
    EXPECT_EQ(printed(R"(#include <mutex>
        #include <thread>
        std::once_flag once;
        void start() { std::cout << "start "; }
        void work(int n) { std::call_once(once, start); std::cout << n << " "; }
        int main() {
            std::thread a(work, 1);
            a.join();
            std::thread b(work, 2);
            b.join();
        })",
                      kCpp11),
              "start 1 2 ");
}

// =============================================================================
// Notifications
// =============================================================================

TEST(Concurrency, AConditionVariableWakesAThread) {
    EXPECT_EQ(printed(R"(#include <condition_variable>
        #include <mutex>
        #include <thread>
        std::mutex m;
        std::condition_variable cv;
        bool ready = false;
        int main() {
            std::thread t([] {
                std::unique_lock<std::mutex> lock(m);
                cv.wait(lock, [] { return ready; });
                std::cout << "go";
            });
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            std::cout << "ready ";
            { std::lock_guard<std::mutex> lock(m); ready = true; }
            cv.notify_one();
            t.join();
        })",
                      kCpp11),
              "ready go");
}

TEST(Concurrency, ProducerAndConsumer) {
    EXPECT_EQ(printed(R"(#include <condition_variable>
        #include <mutex>
        #include <queue>
        #include <thread>
        std::queue<int> jobs;
        std::mutex m;
        std::condition_variable cv;
        bool finished = false;
        void produce() {
            for (int i = 1; i <= 4; ++i) {
                { std::lock_guard<std::mutex> lock(m); jobs.push(i); }
                cv.notify_all();
            }
            std::lock_guard<std::mutex> lock(m);
            finished = true;
            cv.notify_all();
        }
        void consume(int& sum) {
            while (true) {
                std::unique_lock<std::mutex> lock(m);
                cv.wait(lock, [] { return finished || !jobs.empty(); });
                if (jobs.empty()) return;
                sum += jobs.front();
                jobs.pop();
            }
        }
        int main() {
            int a = 0, b = 0;
            std::thread p(produce), x(consume, std::ref(a)), y(consume, std::ref(b));
            p.join(); x.join(); y.join();
            std::cout << a + b;
        })",
                      kCpp11),
              "10");
}

TEST(Concurrency, WaitingCanHaveALimit) {
    EXPECT_EQ(printed(R"(#include <condition_variable>
        #include <thread>
        int main() {
            std::mutex m;
            std::condition_variable cv;
            std::unique_lock<std::mutex> lock(m);
            bool done = false;
            std::cout << (cv.wait_for(lock, std::chrono::milliseconds(10)) == std::cv_status::timeout);
            std::cout << cv.wait_for(lock, std::chrono::milliseconds(10), [&] { return done; });
            std::thread t([&] {
                std::this_thread::sleep_for(std::chrono::milliseconds(3));
                std::lock_guard<std::mutex> lock(m);
                done = true;
                cv.notify_one();
            });
            std::cout << cv.wait_for(lock, std::chrono::milliseconds(10), [&] { return done; }) << lock.owns_lock();
            lock.unlock();
            t.join();
        })",
                      kCpp11),
              "1011");
}

// =============================================================================
// Atomics
// =============================================================================

TEST(Concurrency, AnAtomicNeedsNoLock) {
    EXPECT_EQ(printed(R"(#include <atomic>
        #include <thread>
        #include <vector>
        std::atomic<int> counter(0);
        int main() {
            std::vector<std::thread> threads;
            for (int i = 0; i < 4; ++i) {
                threads.emplace_back([] { for (int k = 0; k < 100; ++k) counter++; });
            }
            for (auto& t : threads) t.join();
            std::cout << counter << " " << counter.load() << "\n";
        })",
                      kCpp11),
              "400 400\n");
}

TEST(Concurrency, OperationsOfAnAtomic) {
    EXPECT_EQ(printed(R"(#include <atomic>
        int main() {
            std::atomic<int> a{5};
            std::cout << ++a << a++ << a-- << --a << " ";
            a += 10;
            a -= 3;
            std::cout << a << " " << a.fetch_add(2) << " " << a.fetch_sub(1) << " " << a.exchange(40) << " " << a << " ";
            int expected = 1;
            std::cout << a.compare_exchange_strong(expected, 9) << expected;
            std::cout << a.compare_exchange_strong(expected, 9) << a << " ";
            a.store(3, std::memory_order_release);
            int copy = a;
            a = copy * 2;
            std::cout << copy + a.load(std::memory_order_acquire) << " ";
            std::atomic<bool> flag(false);
            if (!flag) std::cout << "off ";
            flag = true;
            if (flag) std::cout << "on ";
            std::atomic_flag once = ATOMIC_FLAG_INIT;
            std::cout << once.test_and_set() << once.test_and_set();
            once.clear();
            std::cout << once.test_and_set();
        })",
                      kCpp11),
              "6675 12 12 14 13 40 0401"
              "9 9 off on 010");
}

TEST(Concurrency, AnAtomicTellsThatTheDataIsReady) {
    EXPECT_EQ(printed(R"(#include <atomic>
        #include <thread>
        int data = 0;
        std::atomic<bool> ready(false);
        int main() {
            std::thread t([] { data = 42; ready.store(true, std::memory_order_release); });
            while (!ready.load(std::memory_order_acquire)) std::this_thread::yield();
            std::cout << data;
            t.join();
        })",
                      kCpp11),
              "42");
}

// =============================================================================
// Mistakes that real threads hide
// =============================================================================

TEST(Concurrency, ADataRaceIsExplained) {
    const auto r = run(R"(#include <thread>
int counter = 0;
void add() {
    for (int i = 0; i < 1000; ++i) {
        ++counter;
    }
}
int main() {
    std::thread a(add);
    std::thread b(add);
    a.join();
    b.join();
})",
                       kCpp11);
    CPPI_REQUIRE(r.result.diagnostics.size() == 2);
    const auto& error = r.result.diagnostics[0];
    EXPECT_EQ(error.code, DiagCode::DataRace);
    EXPECT_EQ(error.severity, Severity::Error);
    EXPECT_EQ(error.range.begin.line, 5U);
    EXPECT_EQ(arg(error, "name"), "counter");
    EXPECT_EQ(arg(error, "thread") + arg(error, "other"), "32");
    const auto& note = r.result.diagnostics[1];
    EXPECT_EQ(note.code, DiagCode::RacingAccess);
    EXPECT_EQ(note.severity, Severity::Note);
    EXPECT_EQ(note.range.begin.line, 5U);
    EXPECT_EQ(arg(note, "thread"), "2");
}

TEST(Concurrency, ARaceIsFoundWhateverTheTurns) {
    // The thread ends long before main reads, and nothing says that it did.
    EXPECT_EQ(stops(R"(#include <thread>
int main() {
    int found = 0;
    std::thread t([&found] {
        found = 7;
    });
    std::this_thread::sleep_for(std::chrono::seconds(5));
    std::cout << found;
    t.join();
})"),
              (Lines{"data-race 8", "racing-access 5"}));
    // In the library's code: the line is that of the program.
    EXPECT_EQ(stops(R"(#include <thread>
#include <vector>
int main() {
    std::vector<int> v;
    std::thread a([&v] {
        v.push_back(1);
    });
    v.push_back(2);
    a.join();
})"),
              (Lines{"data-race 6", "racing-access 8"}));
    // Main reads what a thread changes.
    const Lines found = stops(R"(#include <thread>
bool done = false;
int main() {
    std::thread t([] { done = true; });
    while (!done) {
    }
    t.join();
})");
    CPPI_REQUIRE(found.size() == 2);
    EXPECT_EQ(found[0].substr(0, 9), "data-race");
}

TEST(Concurrency, AClassGuardsItsData) {
    EXPECT_EQ(printed(R"(#include <mutex>
        #include <thread>
        class Counter {
        public:
            void add(int times) {
                for (int i = 0; i < times; ++i) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    ++value_;
                }
            }
            void add_twice(int times) {
                std::thread other([this, times] { add(times); });
                auto mine = [&] {
                    std::unique_lock<std::mutex> lock(mutex_);
                    value_ += times;
                };
                mine();
                other.join();
            }
            int value() const {
                std::lock_guard<std::mutex> lock(mutex_);
                return value_;
            }
        private:
            mutable std::mutex mutex_;
            int value_ = 0;
        };
        int main() {
            Counter counter;
            std::thread a(&Counter::add, &counter, 50);
            std::thread b([&counter] { counter.add(50); });
            counter.add_twice(5);
            a.join();
            b.join();
            std::cout << counter.value();
        })",
                      kCpp11),
              "110");
}

TEST(Concurrency, AnyNameOfTheThreadsLoadsTheirLibrary) {
    const auto cpp14 = standard(Standard::Cpp14);
    EXPECT_EQ(printed("using namespace std::chrono_literals;\nauto t = 100ms;\nstd::cout << t.count();", cpp14), "100");
    EXPECT_EQ(printed("using namespace std::literals;\nstd::cout << (2s).count() << (1'000us).count();", cpp14),
              "21000");
    EXPECT_EQ(printed("using namespace std;\ncout << (1.5h).count() << (3min).count();", cpp14), "1.53");
    EXPECT_EQ(printed("std::cout << std::milli::den;", cpp14), "1000");
    EXPECT_EQ(printed("std::condition_variable_any bell;\nbell.notify_all();\nstd::cout << 1;", cpp14), "1");
    EXPECT_EQ(printed("std::defer_lock_t later;\nstd::cout << 1;", cpp14), "1");
}

TEST(Concurrency, LoadingTheThreadsCostsNothing) {
    const std::string program = "int main() { int n = 1; n += 2; return n; }";
    const auto without = run(program, kCpp20);
    const auto with = run("#include <thread>\n" + program, kCpp20);
    EXPECT_EQ(with.result.operations, without.result.operations);
    const auto ratio = run("int main() { return std::chrono::duration<int, std::ratio<1, 50>>(1).count(); }", kCpp20);
    EXPECT_LT(ratio.result.operations, 12U);
}

TEST(Concurrency, TheDebuggerFollowsTheThreads) {
    const cppi::Interpreter interpreter(cppi::HostRegistry{}, kCpp11);
    const auto compiled = interpreter.compile(
        "#include <thread>\n"
        "int total = 0;\n"
        "void work(int n) {\n"
        "    int twice = n * 2;\n"
        "    total = twice;\n"
        "}\n"
        "int main() {\n"
        "    std::thread t(work, 21);\n"
        "    t.join();\n"
        "    return total;\n"
        "}\n");
    CPPI_REQUIRE(compiled.program);
    auto execution = interpreter.start(*compiled.program);
    execution.set_breakpoint(5);
    EXPECT_EQ(execution.run().status, cppi::RunStatus::Paused);
    const auto stack = execution.call_stack();
    CPPI_REQUIRE(stack.size() == 1);  // that of the thread: what started it is of the library
    EXPECT_EQ(stack.front().function, "work");
    CPPI_REQUIRE(stack.front().locals.size() == 2);
    EXPECT_EQ(stack.front().locals[1].name, "twice");
    EXPECT_EQ(stack.front().locals[1].value, "42");
    execution.step_line();  // the end of the function
    execution.step_line();  // and main, which waited in join()
    EXPECT_EQ(execution.current_location().begin.line, 10U);
    CPPI_REQUIRE(!execution.call_stack().empty());
    EXPECT_EQ(execution.call_stack().front().function, "main");
    EXPECT_EQ(execution.run().status, cppi::RunStatus::Completed);
}

TEST(Concurrency, WhatIsProtectedIsNotARace) {
    // Reading at once, a lock, a join, a notification, an atomic, shared pointers and parts of a whole.
    EXPECT_EQ(printed(R"(#include <atomic>
        #include <memory>
        #include <thread>
        #include <vector>
        struct Point { int x; int y; };
        int main() {
            const std::vector<int> shared = {1, 2, 3};
            Point p = {0, 0};
            int cells[2] = {0, 0};
            auto words = std::make_shared<std::string>("hi");
            std::thread a([&, words] { p.x = shared[0]; cells[0] = shared[2]; std::shared_ptr<std::string> mine = words; });
            std::thread b([&, words] { p.y = shared[0]; cells[1] = shared[2]; std::shared_ptr<std::string> mine = words; });
            words.reset();
            a.join();
            b.join();
            std::cout << p.x + p.y << cells[0] + cells[1];
            p.x = 9;
            std::thread c([&p] { ++p.x; });
            c.join();
            std::cout << p.x;
        })",
                      kCpp11),
              "2610");
}

TEST(Concurrency, ADeadlockIsExplained) {
    const auto r = run(R"(#include <mutex>
#include <thread>
std::mutex a, b;
void first() {
    std::lock_guard<std::mutex> x(a);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    std::lock_guard<std::mutex> y(b);
}
void second() {
    std::lock_guard<std::mutex> y(b);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    std::lock_guard<std::mutex> x(a);
}
int main() {
    std::thread t(first), u(second);
    t.join();
    u.join();
})",
                       kCpp11);
    EXPECT_EQ(r.result.status, cppi::RunStatus::RuntimeError);
    CPPI_REQUIRE(r.result.diagnostics.size() == 4);
    const auto& d = r.result.diagnostics;
    EXPECT_EQ(d[0].code, DiagCode::Deadlock);
    EXPECT_EQ(d[0].range.begin.line, 12U);  // the last one that stopped
    EXPECT_EQ(d[1].code, DiagCode::WaitingThread);
    EXPECT_EQ(d[1].severity, Severity::Note);
    EXPECT_EQ(arg(d[1], "thread") + arg(d[1], "owner") + arg(d[1], "target"), "1-2");
    EXPECT_EQ(d[1].range.begin.line, 16U);
    EXPECT_EQ(arg(d[2], "thread") + arg(d[2], "owner"), "23");
    EXPECT_EQ(d[2].range.begin.line, 7U);
    EXPECT_EQ(arg(d[3], "thread") + arg(d[3], "owner"), "32");
    EXPECT_EQ(d[3].range.begin.line, 12U);
}

TEST(Concurrency, WaitingForNobodyIsADeadlock) {
    EXPECT_EQ(stops(R"(#include <mutex>
std::mutex m;
int main() {
    m.lock();
    m.lock();
})"),
              (Lines{"deadlock 5", "waiting-thread 5"}));
    EXPECT_EQ(stops(R"(#include <condition_variable>
int main() {
    std::mutex m;
    std::condition_variable cv;
    std::unique_lock<std::mutex> lock(m);
    cv.wait(lock);
})"),
              (Lines{"deadlock 6", "waiting-thread 6"}));
    // A thread that ends with the mutex: nobody can unlock it any more.
    EXPECT_EQ(stops(R"(#include <mutex>
#include <thread>
std::mutex m;
int main() {
    std::thread t([] { m.lock(); });
    t.join();
    std::lock_guard<std::mutex> lock(m);
})"),
              (Lines{"deadlock 7", "waiting-thread 7"}));
}

TEST(Concurrency, OnlyTheOwnerUnlocks) {
    EXPECT_EQ(stops(R"(#include <mutex>
#include <thread>
int main() {
    std::mutex m;
    m.lock();
    std::thread t([&m] {
        m.unlock();
    });
    t.join();
})"),
              Lines{"mutex-not-owned 7"});
    EXPECT_EQ(stops("#include <mutex>\nint main() {\n    std::mutex m;\n    m.unlock();\n}"),
              Lines{"mutex-not-owned 4"});
}

TEST(Concurrency, AThreadMayOutliveWhatItUses) {
    EXPECT_EQ(stops(R"(#include <thread>
void start() {
    int n = 5;
    std::thread t([&n] {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        ++n;
    });
    t.detach();
}
int main() {
    start();
    std::this_thread::sleep_for(std::chrono::milliseconds(9));
})"),
              Lines{"invalid-pointer 6"});
}

// =============================================================================
// C++20
// =============================================================================

TEST(Concurrency, AJthreadJoinsByItself) {
    EXPECT_EQ(printed(R"(#include <thread>
        int main() {
            {
                std::jthread t([] { std::cout << "work "; });
                std::jthread u([](int n) { std::cout << n << " "; }, 4);
            }
            std::cout << "done ";
            std::jthread until([](std::stop_token stop) {
                int turns = 0;
                while (!stop.stop_requested()) { ++turns; std::this_thread::yield(); }
                std::cout << (turns > 0) << " stopped";
            });
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        })",
                      kCpp20),
              "work 4 done 1 stopped");
}

TEST(Concurrency, EachNameHasItsStandard) {
    EXPECT_EQ(compile_error("#include <thread>\nvoid f() {}\nint main() { std::thread t(f); t.join(); }"),
              DiagCode::LibraryRequiresStandard);
    EXPECT_EQ(
        compile_error("#include <mutex>\nint main() { std::mutex m; std::scoped_lock<std::mutex> lock(m); }", kCpp11),
        DiagCode::LibraryRequiresStandard);
    EXPECT_EQ(compile_error("#include <mutex>\nint main() { std::mutex m; std::lock_guard lock(m); }", kCpp11),
              DiagCode::FeatureRequiresStandard);
    EXPECT_EQ(compile_error("#include <thread>\nint main() { std::jthread t([] {}); }", kCpp17),
              DiagCode::LibraryRequiresStandard);
}
