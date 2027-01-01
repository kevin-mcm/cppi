/// @file StaticLocalsTest.cpp
/// @brief Tests of the static variables of a function: when they are initialized,
/// what they keep, and when they are destroyed.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramRunner.hpp"

#include <gtest/gtest.h>

using namespace cppi;
using cppi_test::compile_error;
using cppi_test::printed;
using cppi_test::run;
using cppi_test::standard;

namespace {

const Options cpp98 = standard(Standard::Cpp98);
const Options cpp11 = standard(Standard::Cpp11);

}  // namespace

TEST(StaticLocals, TheyKeepTheirValueBetweenCalls) {
    EXPECT_EQ(printed(R"(
        int next() {
            static int calls = 0;
            return ++calls;
        }
        int main() {
            next();
            next();
            std::cout << next();
        })",
                      cpp98),
              "3");
}

TEST(StaticLocals, WithoutAnInitializerTheyStartAtZero) {
    EXPECT_EQ(printed(R"(
        int next() {
            static int calls;
            static double sum;
            calls++;
            sum += 0.5;
            return calls * 10 + int(sum);
        }
        int main() {
            next();
            next();
            std::cout << next();
        })",
                      cpp98),
              "31");
}

TEST(StaticLocals, TheInitializerRunsTheFirstTime) {
    EXPECT_EQ(printed(R"(
        int make() {
            std::cout << "make ";
            return 5;
        }
        int get() {
            static int value = make();
            return value++;
        }
        int keep(int x) {
            static int first = x;
            return first;
        }
        int main() {
            std::cout << "start ";
            std::cout << get();
            std::cout << get() << ' ';
            std::cout << keep(4);
            std::cout << keep(9);
        })",
                      cpp98),
              "start make 56 44");
}

TEST(StaticLocals, TheyWorkInLoopsMembersLambdasAndTemplates) {
    EXPECT_EQ(printed(R"(
        class Cow {
            int id;

        public:
            Cow() {
                static int next = 1;
                id = next++;
            }
            int get() const { return id; }
        };
        template <class T>
        int count() {
            static int n = 0;
            return ++n;
        }
        int main() {
            for (int i = 0; i < 3; i++) {
                static int n = 10;
                n++;
                std::cout << n << ' ';
            }
            Cow a, b;
            std::cout << a.get() << b.get() << ' ';
            auto next = [] {
                static int n = 0;
                return ++n;
            };
            next();
            std::cout << next() << ' ';
            count<int>();
            count<char>();
            std::cout << count<int>() << count<char>();
        })",
                      cpp11),
              "11 12 13 12 2 22");
}

TEST(StaticLocals, TheyCanBeArraysConstantsAndReferences) {
    EXPECT_EQ(printed(R"(
        int total = 3;
        int& get() {
            static int& r = total;
            return r;
        }
        const char* name(int i) {
            static const char* names[] = {"hay", "cow", "hen"};
            static const int count = 3;
            return i < count ? names[i] : "?";
        }
        int main() {
            get() = 8;
            std::cout << total << name(1) << name(5);
        })",
                      cpp98),
              "8cow?");
}

TEST(StaticLocals, AConstantOneCostsNothing) {
    const auto with = run(R"(
        int next() { static int calls = 0; return ++calls; }
        int main() { next(); next(); })",
                          cpp98);
    const auto without = run(R"(
        int calls = 0;
        int next() { return ++calls; }
        int main() { next(); next(); })",
                             cpp98);
    EXPECT_LE(with.result.operations, without.result.operations);
}

// --- Objects -----------------------------------------------------------------

TEST(StaticLocals, AnObjectIsDestroyedWhenTheProgramEnds) {
    EXPECT_EQ(printed(R"(
        struct Log {
            Log() { std::cout << "open "; }
            ~Log() { std::cout << "close"; }
            void say(int n) { std::cout << n << ' '; }
        };
        Log& log() {
            static Log only;
            return only;
        }
        int main() {
            std::cout << "start ";
            log().say(1);
            log().say(2);
            std::cout << "end ";
        })",
                      cpp98),
              "start open 1 2 end close");
}

TEST(StaticLocals, OneThatIsNeverReachedIsNotDestroyed) {
    EXPECT_EQ(printed(R"(
        struct Log {
            Log() { std::cout << "open "; }
            ~Log() { std::cout << "close "; }
        };
        void log() { static Log only; }
        int main() { std::cout << "nothing"; })",
                      cpp98),
              "nothing");
}

TEST(StaticLocals, TheLastConstructedIsTheFirstDestroyed) {
    EXPECT_EQ(printed(R"(
        struct Animal {
            char name;
            Animal(char n) : name(n) { std::cout << name; }
            ~Animal() { std::cout << char(name - 32); }
        };
        void a() { static Animal animal('a'); }
        void b() { static Animal animal('b'); }
        void c() { static Animal animal('c'); }
        Animal g('g');
        int main() {
            c();
            a();
            c();
            std::cout << '|';
            Animal l('l');
        })",
                      cpp98),
              "gca|lLACG");
}

TEST(StaticLocals, OneUsedToBuildAGlobalOutlivesIt) {
    EXPECT_EQ(printed(R"(
        struct Log {
            Log() { std::cout << "open "; }
            ~Log() { std::cout << "close"; }
            void say(const char* text) { std::cout << text; }
        };
        Log& log() {
            static Log only;
            return only;
        }
        struct Barn {
            Barn() { log().say("barn "); }
            ~Barn() { log().say("bye "); }
        };
        Barn barn;
        int main() { std::cout << "main "; })",
                      cpp98),
              "open barn main bye close");
}

TEST(StaticLocals, AnExceptionLeavesItForTheNextTime) {
    EXPECT_EQ(printed(R"(
        int tries = 0;
        int make() {
            if (++tries < 3) {
                throw tries;
            }
            return 7;
        }
        int get() {
            static int value = make();
            return value;
        }
        int main() {
            for (int i = 0; i < 4; i++) {
                try {
                    std::cout << get();
                } catch (int e) {
                    std::cout << 'x' << e << ' ';
                }
            }
        })",
                      cpp98),
              "x1 x2 77");
}

TEST(StaticLocals, TheyAreAFeature) {
    Options locked = cpp98;
    locked.locked.add(Feature::StaticLocals);
    EXPECT_EQ(compile_error("int next() { static int n = 0; return ++n; }", locked), DiagCode::FeatureLocked);
}

TEST(StaticLocalsThreads, OnlyOneThreadInitializesIt) {
    EXPECT_EQ(printed(R"(
        #include <thread>
        struct Barn {
            int cows;
            Barn() : cows(0) {
                std::cout << "built ";
                for (int i = 0; i < 500; i++) {
                    cows++;
                }
            }
            ~Barn() { std::cout << "gone"; }
        };
        Barn& barn() {
            static Barn only;
            return only;
        }
        int main() {
            int x = 0, y = 0;
            std::thread a([&] { x = barn().cows; });
            std::thread b([&] { y = barn().cows; });
            a.join();
            b.join();
            std::cout << x << ' ' << y << ' ';
        })",
                      cpp11),
              "built 500 500 gone");
}
