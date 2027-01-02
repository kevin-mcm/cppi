/// @file AggregatesTest.cpp
/// @brief Tests of the values that a class without constructors gets with braces.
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
    {"ClassWithABaseAndBraces", Standard::Cpp17, std::nullopt, R"cpp(
struct Animal {
    int legs;
    const char* name;
};
struct Dog : Animal {
    int age;
};
int main() {
    Dog d{{4, "Rex"}, 3};
    Dog e = {{4}, 5};
    Dog f{};
    std::cout << d.legs << d.name << d.age << e.legs << (e.name == nullptr) << e.age << f.legs << f.age << '\n';
}
)cpp", "4Rex341500\n"},
    {"ClassWithTwoBasesAndBraces", Standard::Cpp17, std::nullopt, R"cpp(
#include <string>
struct A {
    int a = 7;
};
struct B {
    B(int n) : b(n) {}
    int b;
};
struct C : A, B {
    std::string s = "s";
};
int main() {
    C c{{}, 2};
    C d{{}, {3}, "t"};
    C e{A(), B(4)};
    std::cout << c.a << c.b << c.s << d.a << d.b << d.s << e.b << e.s << '\n';
}
)cpp", "72s73t4s\n"},
    {"CopyWithBraces", Standard::Cpp11, std::nullopt, R"cpp(
struct P {
    int x, y;
};
struct Q {
    P p;
    int z;
};
int main() {
    P a = {1, 2};
    P b{a};
    Q q{a, 3};
    Q r{q};
    const P c{b};
    std::cout << b.x << b.y << q.p.y << q.z << r.z << c.y << '\n';
}
)cpp", "122332\n"},
    {"CopyWithBracesOfAClassWithABase", Standard::Cpp17, std::nullopt, R"cpp(
struct P {
    int x;
};
struct Q : P {
    int z;
};
int main() {
    Q a{{1}, 2};
    Q b{a};
    P p{a};
    std::cout << b.x << b.z << p.x << '\n';
}
)cpp", "121\n"},
    {"ArrayOfClassesWithBraces", Standard::Cpp11, std::nullopt, R"cpp(
struct P {
    int x, y;
};
int main() {
    P all[2]{{1, 2}, {3, 4}};
    P one{all[1]};
    std::cout << one.x << all[0].y << '\n';
}
)cpp", "32\n"},
    {"CopiedFromATemporary", Standard::Cpp11, Feature::InitializerLists, R"cpp(
struct P {
    int x, y;
};
P make() {
    return P{5, 6};
}
int main() {
    P a{make()};
    P b = {make()};
    std::cout << a.x << b.y << '\n';
}
)cpp", "56\n"},
};

const Mistake kMistakes[] = {
    {"WrongValueInAList", Standard::Cpp11, R"cpp(
struct P {
    int x, y;
};
int main() {
    P a = {1, 2};
    int n{a};
}
)cpp", DiagCode::CannotConvert},
    {"TooManyValuesForAClassWithABase", Standard::Cpp17, R"cpp(
struct A {
    int x;
};
struct B : A {
    int y;
};
int main() {
    B b{{1}, 2, 3};
}
)cpp", DiagCode::TooManyInitializers},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Aggregates, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Aggregates, Mistakes, testing::ValuesIn(kMistakes), row_name);
