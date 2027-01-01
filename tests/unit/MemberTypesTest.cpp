/// @file MemberTypesTest.cpp
/// @brief Tests of the types written inside a class (classes, enums, templates)
/// and of the names that belong to an instance of a class template.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramRunner.hpp"

#include <gtest/gtest.h>

#include <string>

using namespace cppi;
using cppi_test::compile_error;
using cppi_test::printed;
using cppi_test::standard;

namespace {

const Options cpp98 = standard(Standard::Cpp98);
const Options cpp11 = standard(Standard::Cpp11);
const Options cpp17 = standard(Standard::Cpp17);

}  // namespace

// --- Classes inside classes --------------------------------------------------

TEST(MemberTypes, AClassCanHoldAnother) {
    EXPECT_EQ(printed(R"(
        class List {
        public:
            List() : head_(0) {}
            ~List() {
                while (head_ != 0) {
                    Node* next = head_->next;
                    delete head_;
                    head_ = next;
                }
            }
            void push(int value) { head_ = new Node(value, head_); }
            int sum() const {
                int total = 0;
                for (const Node* n = head_; n != 0; n = n->next) {
                    total += n->value;
                }
                return total;
            }

        private:
            struct Node {
                int value;
                Node* next;
                Node(int v, Node* n) : value(v), next(n) {}
            };
            Node* head_;
        };
        int main() {
            List list;
            list.push(1);
            list.push(2);
            list.push(3);
            std::cout << list.sum();
        })",
                      cpp98),
              "6");
}

TEST(MemberTypes, OutsideItIsNamedWithTheClass) {
    EXPECT_EQ(printed(R"(
        struct Farm {
            struct Plot { int x; int y; };
            Plot plot;
        };
        int main() {
            Farm::Plot p = {3, 4};
            Farm farm = {{1, 2}};
            std::cout << p.x + p.y << ' ' << farm.plot.x + farm.plot.y;
        })",
                      cpp98),
              "7 3");
    EXPECT_EQ(compile_error("struct Farm { struct Plot { int x; }; }; int main() { Plot p; }"), DiagCode::UnknownType);
}

TEST(MemberTypes, APrivateOneStaysInsideTheClass) {
    EXPECT_EQ(compile_error("class Farm { struct Plot { int x; }; }; int main() { Farm::Plot p; }"),
              DiagCode::InaccessibleMember);
    EXPECT_EQ(compile_error("class Farm { enum Crop { Hay }; }; int main() { Farm::Crop c; }"),
              DiagCode::InaccessibleMember);
    EXPECT_EQ(compile_error("class Farm { enum Crop { Hay }; }; int main() { int c = Farm::Hay; }"),
              DiagCode::InaccessibleMember);
    // What a function of the class returns can be used without naming its type.
    EXPECT_EQ(printed(R"(
        class Farm {
            struct Plot { int x; };
        public:
            Plot plot() const { Plot p = {5}; return p; }
        };
        int main() { Farm farm; std::cout << farm.plot().x; })"),
              "5");
}

TEST(MemberTypes, TheInnerClassUsesThePrivateMembersOfTheOuterOne) {
    EXPECT_EQ(printed(R"(
        class Bank {
            int secret;
            static int rate() { return 2; }
        public:
            Bank() : secret(21) {}
            struct Auditor {
                int look(const Bank& bank) const { return bank.secret * rate(); }
            };
        };
        int main() { std::cout << Bank::Auditor().look(Bank()); })",
                      cpp98),
              "42");
    // Not the other way round.
    EXPECT_EQ(compile_error(R"(
        class Bank {
            class Safe { int gold; };
            Safe safe;
        public:
            int gold() const { return safe.gold; }
        };
        int main() { Bank().gold(); })"),
              DiagCode::InaccessibleMember);
}

TEST(MemberTypes, TheInnerBodiesSeeTheWholeOuterClass) {
    EXPECT_EQ(printed(R"(
        struct Outer {
            struct Inner {
                int twice() const { Outer o; return o.late * 2 + limit; }
            };
            int late;
            static const int limit = 100;
            Outer() : late(4) {}
        };
        int main() { std::cout << Outer::Inner().twice(); })",
                      cpp98),
              "108");
}

TEST(MemberTypes, ClassesInsideClassesInsideClasses) {
    EXPECT_EQ(printed(R"(
        struct A {
            struct B {
                struct C {
                    int value() const { return 7; }
                    static int count() { return 3; }
                };
                C c;
            };
            B b;
        };
        int main() {
            A a;
            A::B::C c;
            std::cout << a.b.c.value() << c.value() << A::B::C::count();
        })",
                      cpp98),
              "773");
}

TEST(MemberTypes, DeclaredInsideAndDefinedOutside) {
    EXPECT_EQ(printed(R"(
        class Engine {
            struct Parts;
            Parts* parts_;
        public:
            Engine();
            ~Engine();
            int power() const;
        };
        struct Engine::Parts {
            int pistons;
            int force() const { return pistons * 10; }
        };
        Engine::Engine() : parts_(new Parts) { parts_->pistons = 4; }
        Engine::~Engine() { delete parts_; }
        int Engine::power() const { return parts_->force(); }
        int main() { std::cout << Engine().power(); })",
                      cpp98),
              "40");
}

TEST(MemberTypes, TheFunctionsOfTheInnerClassCanBeDefinedOutside) {
    EXPECT_EQ(printed(R"(
        struct Shape {
            struct Point {
                int x;
                int y;
                Point(int a, int b);
                int dot(const Point& other) const;
            };
            Point move(Point p, int by) const;
        };
        Shape::Point::Point(int a, int b) : x(a), y(b) {}
        int Shape::Point::dot(const Point& other) const { return x * other.x + y * other.y; }
        Shape::Point Shape::move(Point p, int by) const { return Point(p.x + by, p.y + by); }
        int main() {
            Shape::Point a(1, 2);
            Shape::Point b = Shape().move(a, 2);
            std::cout << a.dot(b);
        })",
                      cpp98),
              "11");
}

TEST(MemberTypes, TheParametersOfAFunctionDefinedOutsideAreReadInTheClass) {
    EXPECT_EQ(printed(R"(
        struct Road {
            typedef int length;
            length total(length a, length b) const;
        };
        Road::length Road::total(length a, length b) const { return a + b; }
        int main() { std::cout << Road().total(2, 3); })",
                      cpp98),
              "5");
    // What it returns is written before the class is named.
    EXPECT_EQ(compile_error(R"(
        struct Road { typedef int length; length total() const; };
        length Road::total() const { return 1; }
        int main() {})"),
              DiagCode::UnknownType);
}

TEST(MemberTypes, AnInnerClassWithVirtualFunctionsAndBases) {
    EXPECT_EQ(printed(R"(
        struct Zoo {
            struct Animal {
                virtual ~Animal() {}
                virtual int legs() const = 0;
            };
            struct Dog : Animal {
                int legs() const { return 4; }
            };
            struct Bird : public Animal {
                int legs() const { return 2; }
            };
        };
        struct Snake : Zoo::Animal {
            int legs() const { return 0; }
        };
        int main() {
            Zoo::Dog dog;
            Zoo::Bird bird;
            Snake snake;
            const Zoo::Animal* all[] = {&dog, &bird, &snake};
            for (int i = 0; i < 3; ++i) std::cout << all[i]->legs();
        })",
                      cpp98),
              "420");
}

TEST(MemberTypes, AClassInheritsTheTypesOfItsBase) {
    EXPECT_EQ(printed(R"(
        struct Base {
            struct Item { int value; };
            enum Kind { Small, Big };
        };
        struct Derived : Base {
            Item item;
            Kind kind;
            int total() const { return item.value + (kind == Big ? 10 : 1); }
        };
        int main() {
            Derived d;
            d.item.value = 5;
            d.kind = Derived::Big;
            Derived::Item other = {2};
            std::cout << d.total() + other.value;
        })",
                      cpp98),
              "17");
}

TEST(MemberTypes, ALocalNameHidesTheTypeOfTheClass) {
    EXPECT_EQ(printed(R"(
        struct Outer {
            struct Item { int value() const { return 1; } };
            int run() const {
                struct Item { int value() const { return 2; } };
                return Item().value() * 10 + Outer::Item().value();
            }
        };
        int main() { std::cout << Outer().run(); })"),
              "21");
}

// --- Enums inside classes ------------------------------------------------------

TEST(MemberTypes, AnEnumInsideAClass) {
    EXPECT_EQ(printed(R"(
        class Light {
        public:
            enum Color { Red, Yellow, Green };
            Light() : color_(Red) {}
            void next() {
                switch (color_) {
                    case Red: color_ = Green; break;
                    case Green: color_ = Yellow; break;
                    default: color_ = Red; break;
                }
            }
            Color color() const { return color_; }
        private:
            Color color_;
        };
        int main() {
            Light light;
            light.next();
            std::cout << (light.color() == Light::Green);
            Light::Color c = Light::Yellow;
            light.next();
            std::cout << (light.color() == c) << Light::Green;
        })",
                      cpp98),
              "112");
}

TEST(MemberTypes, AScopedEnumInsideAClass) {
    EXPECT_EQ(printed(R"(
        struct Door {
            enum class State { Open, Closed };
            State state = State::Closed;
            bool open() const { return state == State::Open; }
        };
        int main() {
            Door door;
            std::cout << door.open();
            door.state = Door::State::Open;
            std::cout << door.open();
        })",
                      cpp11),
              "01");
}

// --- Templates -----------------------------------------------------------------

TEST(MemberTypes, AClassInsideAClassTemplate) {
    EXPECT_EQ(printed(R"(
        template <class T>
        class Stack {
            struct Node {
                T value;
                Node* below;
                Node(const T& v, Node* b) : value(v), below(b) {}
            };
            Node* top_;
            int size_;
        public:
            Stack() : top_(0), size_(0) {}
            ~Stack() { while (size_ > 0) pop(); }
            void push(const T& value) { top_ = new Node(value, top_); ++size_; }
            T pop() {
                Node* old = top_;
                T value = old->value;
                top_ = old->below;
                delete old;
                --size_;
                return value;
            }
        };
        int main() {
            Stack<int> numbers;
            numbers.push(4);
            numbers.push(5);
            Stack<std::string> words;
            words.push("hay");
            std::cout << numbers.pop() << words.pop() << numbers.pop();
        })",
                      cpp98),
              "5hay4");
}

TEST(MemberTypes, TheTypesOfAnInstanceOfATemplate) {
    EXPECT_EQ(printed(R"(
        template <class T>
        struct Box {
            typedef T value_type;
            enum { kSize = 4 };
            enum Kind { Empty, Full };
            struct Lid { T mark; };
            static T zero() { return T(); }
            static const int limit = 9;
        };
        int main() {
            Box<int>::value_type a = 3;
            Box<double>::value_type b = 0.5;
            Box<int>::Lid lid = {8};
            Box<int>::Kind kind = Box<int>::Full;
            std::cout << a + b << ' ' << lid.mark << ' ' << kind << ' ' << Box<int>::kSize << ' ' << Box<int>::limit
                      << ' ' << Box<int>::zero();
        })",
                      cpp98),
              "3.5 8 1 4 9 0");
}

TEST(MemberTypes, TheTypesOfTheLibrary) {
    EXPECT_EQ(printed(R"(
        int main() {
            std::vector<int> v;
            v.push_back(1);
            v.push_back(2);
            std::vector<int>::value_type sum = 0;
            for (std::vector<int>::iterator it = v.begin(); it != v.end(); ++it) sum += *it;
            for (std::vector<int>::const_iterator it = v.begin(); it != v.end(); ++it) sum += *it;
            std::vector<int>::size_type n = v.size();
            std::string::size_type letters = std::string("hay").size();
            std::cout << sum << ' ' << n << ' ' << letters;
        })",
                      cpp98),
              "6 2 3");
}

TEST(MemberTypes, TheTypesOfAParameterOfATemplate) {
    EXPECT_EQ(printed(R"(
        template <class C>
        typename C::value_type total(const C& items) {
            typename C::value_type sum = typename C::value_type();
            for (typename C::const_iterator it = items.begin(); it != items.end(); ++it) sum += *it;
            return sum;
        }
        template <class T>
        struct Pair { struct Half { T x; }; Half a; Half b; };
        template <class T>
        struct User { typename Pair<T>::Half half; typedef typename Pair<T>::Half Other; Other other; };
        int main() {
            std::vector<double> v;
            v.push_back(1.5);
            v.push_back(2);
            User<int> user;
            user.half.x = 4;
            user.other.x = 5;
            std::cout << total(v) << ' ' << user.half.x + user.other.x;
        })",
                      cpp98),
              "3.5 9");
}

TEST(MemberTypes, AClassTemplateInsideAClass) {
    EXPECT_EQ(printed(R"(
        class Barn {
            int key;
        public:
            Barn() : key(3) {}
            template <class T>
            struct Shelf {
                T item;
                int open(const Barn& barn) const { return barn.key + static_cast<int>(item); }
            };
            Shelf<int> shelf;
        };
        int main() {
            Barn barn;
            barn.shelf.item = 4;
            Barn::Shelf<double> other;
            other.item = 1.5;
            std::cout << barn.shelf.open(barn) << other.open(barn);
        })",
                      cpp98),
              "74");
}

TEST(MemberTypes, WhatIsMissingInAnInstanceIsNamed) {
    const auto missing = [](const std::string& body) {
        return compile_error("template <class T> struct Box { typedef T type; }; int main() { " + body + " }");
    };
    EXPECT_EQ(missing("Box<int>::kind k;"), DiagCode::UnknownType);
    EXPECT_EQ(missing("std::cout << Box<int>::size;"), DiagCode::UnknownIdentifier);
    EXPECT_EQ(missing("Box<int>::open();"), DiagCode::UnknownFunction);
    EXPECT_EQ(missing("Bag<int>::type k;"), DiagCode::UnknownType);
}

TEST(MemberTypes, AFunctionOfABaseThatIsAnInstance) {
    EXPECT_EQ(printed(R"(
        template <class T>
        struct Base {
            T value;
            Base(T v) : value(v) {}
            T get() const { return value; }
        };
        struct Derived : Base<int> {
            Derived() : Base<int>(20) {}
            int get() const { return Base<int>::get() + 1; }
        };
        int main() { std::cout << Derived().get(); })",
                      cpp98),
              "21");
}

// --- Members of a class template defined outside it -----------------------------

TEST(MemberTypes, TheFunctionsOfATemplateDefinedOutsideIt) {
    EXPECT_EQ(printed(R"(
        template <class T>
        class Box {
            T value_;
        public:
            Box(const T& value);
            ~Box();
            T get() const;
            void set(T value);
            void set(T value, int times);
            static int made();
        };
        template <class T>
        Box<T>::Box(const T& value) : value_(value) {}
        template <class T>
        Box<T>::~Box() { std::cout << '.'; }
        template <class U>
        U Box<U>::get() const { return value_; }
        template <class T>
        void Box<T>::set(T value) { value_ = value; }
        template <class T>
        void Box<T>::set(T value, int times) { value_ = value * times; }
        template <class T>
        int Box<T>::made() { return 1; }
        int main() {
            Box<int> a(1);
            a.set(2);
            std::cout << a.get();
            a.set(2, 5);
            Box<double> b(0.5);
            std::cout << a.get() << b.get() << Box<int>::made();
        })",
                      cpp98),
              "2100.51..");
}

TEST(MemberTypes, DefinedAfterTheInstanceIsUsed) {
    EXPECT_EQ(printed(R"(
        template <class T> struct Box { T twice(T x) const; };
        int use(const Box<int>& box) { return box.twice(4); }
        template <class T> T Box<T>::twice(T x) const { return x * 2; }
        int main() { Box<int> box; std::cout << use(box); })",
                      cpp98),
              "8");
}

TEST(MemberTypes, AFunctionThatTheTemplateDoesNotDeclare) {
    EXPECT_EQ(compile_error(R"(
        template <class T> struct Box { T get() const; };
        template <class T> T Box<T>::take() const { return T(); }
        int main() { Box<int> box; })"),
              DiagCode::NoMember);
}

TEST(MemberTypes, AStaticMemberOfATemplate) {
    EXPECT_EQ(printed(R"(
        template <class T>
        struct Counter {
            static int count;
            Counter() { ++count; }
        };
        template <class T>
        int Counter<T>::count = 10;
        int main() {
            Counter<int> a, b;
            Counter<double> c;
            std::cout << Counter<int>::count << ' ' << Counter<double>::count;
        })",
                      cpp98),
              "12 11");
    EXPECT_EQ(printed(R"(
        template <class T>
        struct Counter {
            inline static int count = 5;
            Counter() { ++count; }
        };
        int main() { Counter<int> a; Counter<char> b, c; std::cout << a.count << b.count; })",
                      cpp17),
              "67");
}

TEST(MemberTypes, AnEmptyListOfArgumentsIsNotDeduction) {
    EXPECT_EQ(printed(R"(
        template <class T = int>
        struct Box {
            T value;
            Box() : value(4) {}
        };
        struct Gift : Box<> {};
        int main() {
            Box<> box;
            Gift gift;
            std::cout << box.value << Box<>().value << gift.value;
        })",
                      cpp11),
              "444");
}

// --- What the class can use in its own declarations ------------------------------

TEST(MemberTypes, APrivateConstantInTheDeclarationsOfItsClass) {
    EXPECT_EQ(printed(R"(
        class Field {
            static const int kSize = 3;
            enum { kUsual = 2 };
            int cells[kSize];
        public:
            Field() { for (int i = 0; i < kSize; ++i) cells[i] = i; }
            int get(int i = kUsual) const { return cells[i]; }
            int first(int i = kSize - 3) const;
        };
        int Field::first(int i) const { return cells[i]; }
        int main() { Field field; std::cout << field.get() << field.get(1) << field.first(); })",
                      cpp98),
              "210");
}

TEST(MemberTypes, TheInitializerOfAMemberUsesTheOtherMembers) {
    EXPECT_EQ(printed(R"(
        struct Plot {
            int side = 3;
            int area = side * side;
            int* corner = &side;
            int twice = 2 * count();
            int count() const { return side; }
        };
        int main() {
            Plot plot;
            Plot large{5};
            *large.corner = 6;
            std::cout << plot.area << ' ' << plot.twice << ' ' << large.area << ' ' << large.side;
        })",
                      standard(Standard::Cpp14)),
              "9 6 25 6");
}

TEST(MemberTypes, TheInitializerOfAMemberMeansWhatItMeansInItsClass) {
    EXPECT_EQ(printed(R"(
        const int speed = 3;
        struct Cart { int wheels = speed; };
        struct Truck {
            int wheels = speed;
            Truck(int speed) { wheels += speed; }
        };
        int main() {
            const int speed = 9;
            Cart cart;
            Truck truck(speed);
            const int size = 4;
            struct Local { int cells = size; };
            Local local;
            std::cout << cart.wheels << ' ' << truck.wheels << ' ' << local.cells;
        })",
                      cpp11),
              "3 12 4");
}

TEST(MemberTypes, DefaultedOutsideTheClass) {
    EXPECT_EQ(printed(R"(
        class Barn {
            struct Impl;
            std::unique_ptr<Impl> impl;
            int size = 1;
        public:
            Barn();
            ~Barn();
            Barn(Barn&&);
            Barn& operator=(Barn&&);
            int hay() const;
        };
        struct Barn::Impl { int hay = 8; };
        Barn::Barn() : impl(std::make_unique<Impl>()) {}
        Barn::~Barn() = default;
        Barn::Barn(Barn&&) = default;
        Barn& Barn::operator=(Barn&&) = default;
        int Barn::hay() const { return impl ? impl->hay + size : 0; }
        template <class T> struct Box { T value; Box(); Box(const Box&); };
        template <class T> Box<T>::Box() = default;
        template <class T> Box<T>::Box(const Box&) = default;
        int main() {
            Barn a;
            Barn b = std::move(a);
            std::cout << a.hay() << b.hay();
            a = std::move(b);
            std::cout << a.hay() << b.hay();
            Box<int> box;
            box.value = 5;
            Box<int> copy = box;
            std::cout << copy.value;
        })",
                      standard(Standard::Cpp14)),
              "09905");
}
