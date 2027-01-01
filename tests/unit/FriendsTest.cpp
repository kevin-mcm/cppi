/// @file FriendsTest.cpp
/// @brief Tests of `friend`, of finding functions through their arguments, and of
/// functions and templates that are declared in one place and defined in another.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramRunner.hpp"

#include <gtest/gtest.h>

using namespace cppi;
using cppi_test::compile_error;
using cppi_test::printed;
using cppi_test::standard;

namespace {

const Options cpp98 = standard(Standard::Cpp98);
const Options cpp11 = standard(Standard::Cpp11);
const Options cpp20 = standard(Standard::Cpp20);

}  // namespace

// --- Functions ---------------------------------------------------------------

TEST(Friends, AFunctionUsesWhatIsPrivate) {
    EXPECT_EQ(printed(R"(
        class Cow {
            int milk;

        public:
            Cow(int m) : milk(m) {}
            friend int pour(const Cow& cow);
        };
        int pour(const Cow& cow) { return cow.milk; }
        int main() { std::cout << pour(Cow(4)); })",
                      cpp98),
              "4");
}

TEST(Friends, OneCanBeDeclaredBeforeTheClass) {
    EXPECT_EQ(printed(R"(
        class Cow;
        int pour(const Cow& cow);
        class Cow {
            int milk;

        public:
            Cow() : milk(1) {}
            friend int pour(const Cow& cow);
            friend int pour(const Cow& cow, int more);
        };
        int pour(const Cow& cow) { return cow.milk; }
        int pour(const Cow& cow, int more) { return cow.milk + more; }
        int main() {
            Cow cow;
            std::cout << pour(cow) << pour(cow, 4);
        })",
                      cpp98),
              "15");
}

TEST(Friends, OneDefinedInsideTheClassUsesItsNames) {
    EXPECT_EQ(printed(R"(
        class Cow {
            using Litres = int;
            static const int spilled = 3;
            Litres milk = 2;
            friend Litres pour(const Cow& cow) {
                Litres lost = spilled;
                return cow.milk + lost;
            }
        };
        int main() {
            Cow cow;
            std::cout << pour(cow);
        })",
                      cpp11),
              "5");
}

TEST(Friends, OneDefinedInANestedClassAlsoUsesTheOuterOne) {
    EXPECT_EQ(printed(R"(
        class Farm {
            int hens = 1;

        public:
            class Barn {
                int cows = 2;
                friend int count(const Farm& farm, const Barn& barn) { return farm.hens * 10 + barn.cows; }
            };
        };
        int main() { std::cout << count(Farm(), Farm::Barn()); })",
                      cpp11),
              "12");
}

TEST(Friends, TheOperatorsOfAClassCanBeWrittenInIt) {
    EXPECT_EQ(printed(R"(
        class Point {
            int x, y;

        public:
            Point(int a, int b) : x(a), y(b) {}
            friend std::ostream& operator<<(std::ostream& out, const Point& p) { return out << p.x << ',' << p.y; }
            friend Point operator+(Point a, const Point& b) {
                a.x += b.x;
                a.y += b.y;
                return a;
            }
            friend bool operator==(const Point& a, const Point& b) { return a.x == b.x && a.y == b.y; }
        };
        int main() {
            Point a(1, 2), b(3, 4);
            std::cout << a + b << ' ' << (a == b) << (a == a);
        })",
                      cpp11),
              "4,6 01");
}

TEST(Friends, TheComparisonCanBeDefaulted) {
    EXPECT_EQ(printed(R"(
        class Coin {
            int value;

        public:
            Coin(int v) : value(v) {}
            friend bool operator==(const Coin&, const Coin&) = default;
        };
        int main() { std::cout << (Coin(1) == Coin(1)) << (Coin(1) == Coin(2)) << (Coin(1) != Coin(2)); })",
                      cpp20),
              "101");
}

TEST(Friends, AFunctionCanUseAPrivateConstructor) {
    EXPECT_EQ(printed(R"(
        class Ticket {
            int id;
            Ticket(int i) : id(i) {}
            friend Ticket sell(int id);

        public:
            int number() const { return id; }
        };
        Ticket sell(int id) { return Ticket(id); }
        int main() { std::cout << sell(8).number(); })",
                      cpp98),
              "8");
}

TEST(Friends, AFriendOfADerivedClassUsesWhatItInherits) {
    EXPECT_EQ(printed(R"(
        class Animal {
        protected:
            int legs;

        public:
            Animal() : legs(4) {}
        };
        class Cow : public Animal {
            friend int count(const Cow& cow);
        };
        int count(const Cow& cow) { return cow.legs; }
        int main() { std::cout << count(Cow()); })",
                      cpp98),
              "4");
}

// --- Classes and member functions --------------------------------------------

TEST(Friends, AWholeClassCanBeAFriend) {
    EXPECT_EQ(printed(R"(
        class Safe {
            friend class Thief;
            int coins = 9;
        };
        class Thief {
        public:
            int steal(Safe& safe) {
                int taken = safe.coins;
                safe.coins = 0;
                return taken;
            }
        };
        int main() {
            Safe safe;
            Thief thief;
            std::cout << thief.steal(safe) << thief.steal(safe);
        })",
                      cpp11),
              "90");
}

TEST(Friends, AKnownClassNeedsNoKeyword) {
    EXPECT_EQ(printed(R"(
        struct Key;
        class Box {
            friend Key;
            int inside = 3;
        };
        struct Key {
            int open(const Box& box) const { return box.inside; }
        };
        int main() { std::cout << Key{}.open(Box()); })",
                      cpp11),
              "3");
}

TEST(Friends, OnlyOneMemberFunctionCanBeAFriend) {
    const std::string farmer = R"(
        class Cow;
        class Farmer {
        public:
            int milk(const Cow& cow);
            int look(const Cow& cow);
        };
        class Cow {
            int litres;

        public:
            Cow() : litres(6) {}
            friend int Farmer::milk(const Cow& cow);
        };
        int Farmer::milk(const Cow& cow) { return cow.litres; }
    )";
    EXPECT_EQ(printed(farmer + "int main() { std::cout << Farmer().milk(Cow()); }", cpp98), "6");
    EXPECT_EQ(compile_error(farmer + "int Farmer::look(const Cow& cow) { return cow.litres; } int main() {}", cpp98),
              DiagCode::InaccessibleMember);
}

TEST(Friends, ALambdaInAFriendCanUseWhatTheFriendCan) {
    EXPECT_EQ(printed(R"(
        class Cow {
            int milk = 2;
            friend class Farmer;
            friend int pour(const Cow& cow);
        };
        class Farmer {
        public:
            int pour(const Cow& cow) {
                auto read = [&] { return cow.milk; };
                return read();
            }
        };
        int pour(const Cow& cow) {
            struct Jug {
                int fill(const Cow& c) { return c.milk; }
            };
            return [&] { return cow.milk; }() + Jug().fill(cow);
        }
        int main() { std::cout << Farmer().pour(Cow()) << pour(Cow()); })",
                      cpp11),
              "24");
}

// --- Who is not a friend -----------------------------------------------------

TEST(Friends, TheOthersAreStillOutside) {
    const std::string cow = R"(
        class Cow {
            int milk;

        public:
            Cow() : milk(1) {}
            friend int pour(const Cow& cow);
        };
        int pour(const Cow& cow) { return cow.milk; }
    )";
    EXPECT_EQ(compile_error(cow + "int spill(const Cow& cow) { return cow.milk; } int main() {}", cpp98),
              DiagCode::InaccessibleMember);
    // Another function with the same name is another function.
    EXPECT_EQ(compile_error(cow + "int pour(const Cow& cow, int n) { return cow.milk + n; } int main() {}", cpp98),
              DiagCode::InaccessibleMember);
}

TEST(Friends, FriendshipIsNotInherited) {
    EXPECT_EQ(compile_error(R"(
        class Cow { friend class Farmer; int milk; };
        class Farmer { public: int pour(Cow& cow) { return cow.milk; } };
        class Apprentice : public Farmer { public: int spill(Cow& cow) { return cow.milk; } };
        int main() {})",
                            cpp98),
              DiagCode::InaccessibleMember);
}

TEST(Friends, FriendshipDoesNotGoBack) {
    EXPECT_EQ(compile_error(R"(
        class Farmer;
        class Cow { friend class Farmer; int milk; public: int ask(Farmer& farmer); };
        class Farmer { int coins; };
        int Cow::ask(Farmer& farmer) { return farmer.coins; }
        int main() {})",
                            cpp98),
              DiagCode::InaccessibleMember);
}

TEST(Friends, AFriendOfAFriendIsNotAFriend) {
    EXPECT_EQ(compile_error(R"(
        class Cow { friend class Farmer; int milk; };
        class Farmer { friend class Buyer; };
        class Buyer { public: int pour(Cow& cow) { return cow.milk; } };
        int main() {})",
                            cpp98),
              DiagCode::InaccessibleMember);
}

TEST(Friends, TheyAreAFeature) {
    Options locked = cpp98;
    locked.locked.add(Feature::Friends);
    EXPECT_EQ(compile_error("class Cow { friend class Farmer; }; int main() {}", locked), DiagCode::FeatureLocked);
}

// --- Templates ---------------------------------------------------------------

TEST(Friends, AClassTemplateHasItsOwnFriends) {
    EXPECT_EQ(printed(R"(
        template <class T>
        class Box {
            T value;

        public:
            Box(T v) : value(v) {}
            friend std::ostream& operator<<(std::ostream& out, const Box<T>& box) {
                return out << '[' << box.value << ']';
            }
            friend void swap(Box& a, Box& b) {
                T kept = a.value;
                a.value = b.value;
                b.value = kept;
            }
        };
        int main() {
            Box<int> a(1), b(2);
            swap(a, b);
            std::cout << a << b << Box<double>(2.5);
        })",
                      cpp98),
              "[2][1][2.5]");
}

TEST(Friends, AFunctionTemplateCanBeAFriend) {
    EXPECT_EQ(printed(R"(
        class Cow {
            int milk = 7;
            template <class T>
            friend void show(const T& animal);
        };
        template <class T>
        void show(const T& animal) { std::cout << animal.milk; }
        int main() { show(Cow()); })",
                      cpp11),
              "7");
    EXPECT_EQ(printed(R"(
        template <class T>
        class Box {
            T value;

        public:
            Box(T v) : value(v) {}
            template <class U>
            friend std::ostream& operator<<(std::ostream& out, const Box<U>& box);
        };
        template <class U>
        std::ostream& operator<<(std::ostream& out, const Box<U>& box) { return out << box.value; }
        int main() { std::cout << Box<int>(5) << Box<char>('x'); })",
                      cpp98),
              "5x");
}

TEST(Friends, AClassTemplateCanBeAFriend) {
    EXPECT_EQ(printed(R"(
        template <class T> class Farmer;
        class Cow {
            int milk = 7;
            template <class T> friend class Farmer;
        };
        template <class T>
        class Farmer {
        public:
            int pour(const Cow& cow) { return cow.milk; }
        };
        int main() { std::cout << Farmer<int>().pour(Cow()) << Farmer<char>().pour(Cow()); })",
                      cpp11),
              "77");
}

TEST(Friends, OneInstanceCanBeAFriend) {
    const std::string farmer = R"(
        template <class T> struct Farmer;
        class Cow {
            int milk = 3;
            friend struct Farmer<int>;
        };
        template <class T>
        struct Farmer {
            int pour(const Cow& cow) { return cow.milk; }
        };
    )";
    EXPECT_EQ(printed(farmer + "int main() { std::cout << Farmer<int>().pour(Cow()); }", cpp11), "3");
    EXPECT_EQ(compile_error(farmer + "int main() { std::cout << Farmer<char>().pour(Cow()); }", cpp11),
              DiagCode::InaccessibleMember);
}

TEST(Friends, TheParameterOfTheTemplateCanBeAFriend) {
    const std::string pass = R"(
        template <class T>
        class Pass {
            friend T;
            Pass() {}
        };
        class Owner;
        struct Barn {
            int open(Pass<Owner>) { return 42; }
        };
        class Owner {
        public:
            int enter(Barn& barn) { return barn.open(Pass<Owner>()); }
        };
    )";
    EXPECT_EQ(printed(pass + "int main() { Barn barn; std::cout << Owner().enter(barn); }", cpp11), "42");
    EXPECT_EQ(compile_error(pass + "int main() { Barn barn; barn.open(Pass<Owner>()); }", cpp11),
              DiagCode::InaccessibleMember);
}

// --- Functions found through their arguments ---------------------------------

TEST(Friends, AFunctionIsFoundNextToTheClassOfItsArgument) {
    EXPECT_EQ(printed(R"(
        namespace farm {
        struct Cow { int milk; };
        int pour(const Cow& cow) { return cow.milk; }
        class Farmer {
            int coins = 4;
            friend int pay(const Farmer& farmer) { return farmer.coins; }
        };
        }
        int main() {
            farm::Cow cow;
            cow.milk = 7;
            std::cout << pour(cow) << pay(farm::Farmer());
        })",
                      cpp11),
              "74");
}

TEST(Friends, UsingStdSwapPrefersTheOneOfTheClass) {
    EXPECT_EQ(printed(R"(
        namespace farm {
        struct Cow { int milk; };
        void swap(Cow& a, Cow& b) {
            std::cout << "mine ";
            int kept = a.milk;
            a.milk = b.milk;
            b.milk = kept;
        }
        }
        int main() {
            farm::Cow a{1}, b{2};
            using std::swap;
            swap(a, b);
            int x = 3, y = 4;
            swap(x, y);
            std::cout << a.milk << b.milk << x << y;
        })",
                      cpp11),
              "mine 2143");
}

TEST(Friends, WithoutTheClassAFriendIsNotFound) {
    EXPECT_EQ(compile_error("class Cow { friend int legs() { return 4; } }; int main() { return legs(); }", cpp98),
              DiagCode::UnknownFunction);
    EXPECT_EQ(compile_error("namespace farm { struct Cow {}; int legs() { return 4; } } int main() { return legs(); }",
                            cpp98),
              DiagCode::UnknownFunction);
}

// --- Declared in one place and defined in another ----------------------------

TEST(Friends, AFriendIsDefinedOnce) {
    EXPECT_EQ(compile_error(R"(
        class Cow { friend int legs(const Cow&) { return 4; } };
        int legs(const Cow&) { return 5; }
        int main() {})",
                            cpp98),
              DiagCode::Redefinition);
    EXPECT_EQ(
        compile_error("class Cow { friend int legs(const Cow&); }; int main() { Cow cow; return legs(cow); }", cpp98),
        DiagCode::UndefinedFunction);
}

TEST(Friends, AFunctionOfANamespaceCanBeDefinedOutsideIt) {
    EXPECT_EQ(printed(R"(
        namespace farm {
        const int legs = 4;
        int count(int cows);
        }
        int farm::count(int n) { return n * legs; }
        int main() { std::cout << farm::count(3); })",
                      cpp98),
              "12");
    EXPECT_EQ(compile_error("namespace farm { void grow(); } void farm::shrink() {} int main() {}", cpp98),
              DiagCode::NoMember);
}

TEST(Friends, AFunctionTemplateCanBeDeclaredBeforeItIsDefined) {
    EXPECT_EQ(printed(R"(
        template <class T> T twice(T value, int times = 2);
        int main() { std::cout << twice(4) << twice(1.5) << twice(1, 3); }
        template <typename Number>
        Number twice(Number n, int k) { return n * k; })",
                      cpp98),
              "833");
    EXPECT_EQ(compile_error("template <class T> T twice(T value); int main() { return twice(1); }", cpp98),
              DiagCode::UndefinedFunction);
    EXPECT_EQ(compile_error(R"(
        template <class T> T twice(T value) { return value * 2; }
        template <class U> U twice(U other) { return other + other; }
        int main() {})",
                            cpp98),
              DiagCode::Redefinition);
}
