/// @file CastsTest.cpp
/// @brief Tests of dynamic_cast, of casts to references and of the conversions between smart pointers.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramTable.hpp"

using namespace cppi;
using cppi_test::Mistake;
using cppi_test::Mistakes;
using cppi_test::row_name;
using cppi_test::Sample;
using cppi_test::Samples;

namespace {

// clang-format off: each program is formatted on its own
const Sample kSamples[] = {
    {"DynamicCastToAPointer", Standard::Cpp98, Feature::DynamicCast, R"cpp(
struct Animal {
    virtual ~Animal() {}
};
struct Cow : Animal {
    int milk;
    Cow() : milk(3) {}
};
struct Hen : Animal {
    int eggs;
    Hen() : eggs(5) {}
};
int main() {
    Cow cow;
    Hen hen;
    Animal* all[3] = {&cow, &hen, 0};
    for (int i = 0; i < 3; i++) {
        if (Cow* c = dynamic_cast<Cow*>(all[i])) {
            std::cout << "cow " << c->milk << '\n';
        } else if (Hen* h = dynamic_cast<Hen*>(all[i])) {
            std::cout << "hen " << h->eggs << '\n';
        } else {
            std::cout << "none\n";
        }
    }
}
)cpp", "cow 3\nhen 5\nnone\n"},
    {"DynamicCastToAClassInTheMiddle", Standard::Cpp98, Feature::DynamicCast, R"cpp(
struct A {
    int a;
    A() : a(1) {}
    virtual ~A() {}
};
struct B : A {
    int b;
    B() : b(2) {}
};
struct C : B {
    int c;
    C() : c(3) {}
};
int main() {
    C c;
    B b;
    A a;
    A* p = &c;
    A* q = &b;
    A* r = &a;
    std::cout << dynamic_cast<B*>(p)->b << dynamic_cast<C*>(p)->c << (dynamic_cast<C*>(q) == 0)
              << (dynamic_cast<B*>(r) == 0) << '\n';
}
)cpp", "2311\n"},
    {"DynamicCastToAReference", Standard::Cpp98, Feature::DynamicCast, R"cpp(
#include <typeinfo>
struct Shape {
    virtual double area() const { return 0; }
    virtual ~Shape() {}
};
struct Square : Shape {
    double side;
    Square(double s) : side(s) {}
    double area() const { return side * side; }
};
struct Circle : Shape {};
void show(Shape& s) {
    try {
        Square& q = dynamic_cast<Square&>(s);
        q.side += 1;
        std::cout << q.area() << '\n';
    } catch (const std::bad_cast& e) {
        std::cout << "not a square: " << e.what() << '\n';
    }
}
int main() {
    Square s(2);
    Circle c;
    show(s);
    show(c);
    std::cout << dynamic_cast<const Square&>(static_cast<const Shape&>(s)).side << '\n';
}
)cpp", "9\nnot a square: std::bad_cast\n3\n"},
    {"DynamicCastToTheSide", Standard::Cpp98, Feature::DynamicCast, R"cpp(
struct Swims {
    int depth;
    Swims() : depth(4) {}
    virtual ~Swims() {}
};
struct Flies {
    int height;
    Flies() : height(9) {}
    virtual ~Flies() {}
};
struct Duck : Swims, Flies {
    int age;
    Duck() : age(2) {}
};
struct Fish : Swims {};
int main() {
    Duck duck;
    Fish fish;
    Swims* s = &duck;
    Flies* f = dynamic_cast<Flies*>(s);
    std::cout << f->height << dynamic_cast<Duck*>(f)->age << dynamic_cast<Swims*>(f)->depth
              << (dynamic_cast<Flies*>(static_cast<Swims*>(&fish)) == 0) << '\n';
}
)cpp", "9241\n"},
    {"DynamicCastThroughAVirtualBase", Standard::Cpp98, Feature::DynamicCast, R"cpp(
struct Root {
    int id;
    Root() : id(7) {}
    virtual ~Root() {}
};
struct Left : virtual Root {
    int l;
    Left() : l(1) {}
};
struct Right : virtual Root {
    int r;
    Right() : r(2) {}
};
struct Both : Left, Right {
    int b;
    Both() : b(3) {}
};
int main() {
    Both both;
    Root* root = &both;
    Left* left = &both;
    std::cout << dynamic_cast<Both*>(root)->b << dynamic_cast<Right*>(root)->r << dynamic_cast<Right*>(left)->r
              << dynamic_cast<Root*>(left)->id << '\n';
}
)cpp", "3227\n"},
    {"DynamicCastToAClassThatIsThereTwice", Standard::Cpp98, Feature::DynamicCast, R"cpp(
struct Base {
    int n;
    Base() : n(0) {}
    virtual ~Base() {}
};
struct X : Base {};
struct Y : Base {};
struct Z : X, Y {};
struct Other {
    virtual ~Other() {}
};
struct All : Other, Z {};
int main() {
    All all;
    Other* o = &all;
    std::cout << (dynamic_cast<Base*>(o) == 0) << (dynamic_cast<X*>(o) != 0) << '\n';
}
)cpp", "11\n"},
    {"DynamicCastInAConstructorSeesItsOwnClass", Standard::Cpp98, Feature::DynamicCast, R"cpp(
struct A;
bool is_b(A* a);
struct A {
    A() { std::cout << is_b(this); }
    virtual ~A() {}
};
struct B : A {
    B() { std::cout << is_b(this); }
};
bool is_b(A* a) {
    return dynamic_cast<B*>(a) != 0;
}
int main() {
    B b;
    A* a = &b;
    std::cout << is_b(a) << '\n';
}
)cpp", "011\n"},
    {"DynamicCastWithUniquePtrAndAuto", Standard::Cpp14, std::nullopt, R"cpp(
#include <memory>
#include <vector>
struct Tool {
    virtual ~Tool() = default;
};
struct Axe : Tool {
    int uses = 3;
    void chop() { uses--; }
};
struct Rope : Tool {};
int main() {
    std::vector<std::unique_ptr<Tool>> tools;
    tools.push_back(std::make_unique<Axe>());
    tools.push_back(std::make_unique<Rope>());
    int axes = 0;
    for (const auto& t : tools) {
        if (auto* axe = dynamic_cast<Axe*>(t.get())) {
            axe->chop();
            axes += axe->uses;
        }
    }
    std::cout << axes << '\n';
}
)cpp", "2\n"},
    {"StaticCastToAReference", Standard::Cpp98, std::nullopt, R"cpp(
struct Animal {
    int age;
    Animal() : age(2) {}
};
struct Named {
    int letters;
    Named() : letters(4) {}
};
struct Cow : Named, Animal {
    int milk;
    Cow() : milk(6) {}
};
int main() {
    Cow cow;
    Animal& a = static_cast<Animal&>(cow);
    a.age = 3;
    Cow& back = static_cast<Cow&>(a);
    back.milk++;
    const Cow& seen = static_cast<const Cow&>(static_cast<const Animal&>(cow));
    std::cout << cow.age << cow.milk << seen.letters << (&back == &cow) << static_cast<Cow*>(&a)->milk << '\n';
}
)cpp", "37417\n"},
    {"StaticCastToAnRvalueReferenceMoves", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <string>
#include <vector>
int main() {
    std::vector<int> a = {1, 2, 3};
    std::vector<int> b = static_cast<std::vector<int>&&>(a);
    int n = 4;
    static_cast<int&>(n) = 5;
    std::cout << a.size() << b.size() << n << static_cast<const int&>(n) << '\n';
}
)cpp", "0355\n"},
    {"AClassThatKnowsTheOneDerivedFromIt", Standard::Cpp98, std::nullopt, R"cpp(
template <class D>
struct Shape {
    double twice() { return static_cast<D&>(*this).area() * 2; }
    double once() const { return static_cast<const D*>(this)->area(); }
};
struct Square : Shape<Square> {
    double side;
    Square(double s) : side(s) {}
    double area() const { return side * side; }
};
int main() {
    Square s(3);
    std::cout << s.twice() << ' ' << s.once() << '\n';
}
)cpp", "18 9\n"},
    {"SmartPointersToABase", Standard::Cpp14, std::nullopt, R"cpp(
#include <memory>
#include <vector>
struct Animal {
    virtual ~Animal() { std::cout << "~"; }
    virtual int legs() const = 0;
};
struct Cow : Animal {
    int legs() const override { return 4; }
};
struct Hen : Animal {
    int legs() const override { return 2; }
};
std::unique_ptr<Animal> make(bool big) {
    if (big) {
        return std::make_unique<Cow>();
    }
    return std::make_unique<Hen>();
}
int count(const std::shared_ptr<Animal>& a) {
    return a->legs();
}
int main() {
    std::vector<std::unique_ptr<Animal>> all;
    all.push_back(make(true));
    all.push_back(std::make_unique<Hen>());
    std::unique_ptr<Animal> one = std::make_unique<Cow>();
    std::shared_ptr<Cow> cow = std::make_shared<Cow>();
    std::shared_ptr<Animal> animal = cow;
    int legs = one->legs();
    for (const auto& a : all) {
        legs += a->legs();
    }
    std::cout << legs << count(cow) << cow.use_count() << '\n';
    animal = std::make_shared<Hen>();
    std::cout << cow.use_count() << animal->legs() << '\n';
}
)cpp", "1043\n12\n~~~~~"},
};

const Mistake kMistakes[] = {
    {"DynamicCastFromAClassWithoutVirtual", Standard::Cpp98, R"cpp(
struct A {};
struct B : A {};
int main() {
    B b;
    A* a = &b;
    B* c = dynamic_cast<B*>(a);
}
)cpp", DiagCode::NotPolymorphic},
    {"DynamicCastToSomethingThatIsNotAClass", Standard::Cpp98, R"cpp(
struct A {
    virtual ~A() {}
};
int main() {
    A a;
    A* p = &a;
    int* i = dynamic_cast<int*>(p);
}
)cpp", DiagCode::CannotConvert},
    {"DynamicCastToAnObject", Standard::Cpp98, R"cpp(
struct A {
    virtual ~A() {}
};
struct B : A {};
int main() {
    B b;
    A* p = &b;
    B c = dynamic_cast<B>(*p);
}
)cpp", DiagCode::CannotConvert},
    {"DynamicCastThatForgetsConst", Standard::Cpp98, R"cpp(
struct A {
    virtual ~A() {}
};
struct B : A {};
int main() {
    B b;
    const A* p = &b;
    B* c = dynamic_cast<B*>(p);
}
)cpp", DiagCode::CannotConvert},
    {"AUniquePtrToAnotherClass", Standard::Cpp14, R"cpp(
#include <memory>
struct A {};
struct B {};
int main() {
    std::unique_ptr<A> a = std::make_unique<B>();
}
)cpp", DiagCode::NoMatchingFunction},
    {"AUniquePtrToADerivedClass", Standard::Cpp14, R"cpp(
#include <memory>
struct A {
    virtual ~A() {}
};
struct B : A {};
int main() {
    std::unique_ptr<A> a = std::make_unique<B>();
    std::unique_ptr<B> b = std::move(a);
}
)cpp", DiagCode::NoMatchingFunction},
    {"AUniquePtrIsNotCopiedToABase", Standard::Cpp14, R"cpp(
#include <memory>
struct A {
    virtual ~A() {}
};
struct B : A {};
int main() {
    std::unique_ptr<B> b = std::make_unique<B>();
    std::unique_ptr<A> a = b;
}
)cpp", DiagCode::NoMatchingFunction},
    {"StaticCastBetweenClassesWithoutRelation", Standard::Cpp98, R"cpp(
struct A {};
struct B {};
int main() {
    A a;
    B& b = static_cast<B&>(a);
}
)cpp", DiagCode::CannotConvert},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Casts, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Casts, Mistakes, testing::ValuesIn(kMistakes), row_name);
