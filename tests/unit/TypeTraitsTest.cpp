/// @file TypeTraitsTest.cpp
/// @brief Tests of the library about types: std::is_same, std::conditional, std::enable_if...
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
    {"AliasRemoveReferenceT", Standard::Cpp14, std::nullopt, R"cpp(
#include <type_traits>
template <class T>
using Plain = typename std::remove_reference<T>::type;
int main() {
    Plain<int&> a = 3;
    std::remove_reference_t<int&> b = 4;
    b = 5;
    std::cout << a + b << ' ' << std::is_same<Plain<int&>, int>::value << '\n';
}
)cpp", "8 1\n"},
    {"ConditionalAndEnableIf", Standard::Cpp14, std::nullopt, R"cpp(
#include <type_traits>
template <bool Big>
using Number = std::conditional_t<Big, long long, int>;
template <class T>
std::enable_if_t<std::is_integral<T>::value, T> twice(T a) {
    return a * 2;
}
template <class T>
std::enable_if_t<!std::is_integral<T>::value, T> twice(T a) {
    return a * 3;
}
int main() {
    std::cout << sizeof(Number<true>) << sizeof(Number<false>) << ' ' << twice(2) << ' ' << twice(1.5) << '\n';
}
)cpp", "84 4 4.5\n"},
    {"QuestionsAboutTypes", Standard::Cpp11, std::nullopt, R"cpp(
#include <string>
#include <type_traits>
enum Kind { A };
struct Cow {
    virtual void f() {}
};
struct Calf : Cow {};
int main() {
    std::cout << std::is_same<int, int>::value << std::is_same<int, long>::value << std::is_same<int, const int>::value
              << ' ' << std::is_integral<char>::value << std::is_integral<double>::value
              << std::is_floating_point<double>::value << std::is_arithmetic<const int>::value << ' '
              << std::is_signed<int>::value << std::is_signed<unsigned>::value << std::is_unsigned<unsigned>::value
              << ' ' << std::is_class<Cow>::value << std::is_class<int>::value << std::is_class<std::string>::value
              << std::is_enum<Kind>::value << ' ' << std::is_pointer<int*>::value << std::is_pointer<int>::value
              << std::is_pointer<int* const>::value << ' ' << std::is_array<int[3]>::value << std::is_array<int*>::value
              << ' ' << std::is_void<void>::value << std::is_void<int>::value << ' ' << std::is_reference<int&>::value
              << std::is_lvalue_reference<int&&>::value << std::is_rvalue_reference<int&&>::value << ' '
              << std::is_const<const int>::value << std::is_const<int>::value << std::is_const<const int*>::value
              << std::is_const<int* const>::value << ' ' << std::is_base_of<Cow, Calf>::value
              << std::is_base_of<Calf, Cow>::value << ' ' << std::is_convertible<int, double>::value
              << std::is_convertible<std::string, int>::value << std::is_convertible<const char*, std::string>::value
              << '\n';
}
)cpp", "100 1011 101 1011 101 10 10 101 1001 10 101\n"},
    {"ChangingTypes", Standard::Cpp14, std::nullopt, R"cpp(
#include <type_traits>
template <class A, class B>
const char* same() {
    return std::is_same<A, B>::value ? "=" : "!";
}
int main() {
    std::cout << same<std::remove_reference_t<int&>, int>() << same<std::remove_reference_t<int&&>, int>()
              << same<std::remove_const_t<const int>, int>() << same<std::remove_const_t<const int*>, const int*>()
              << same<std::remove_cv_t<const int>, int>() << same<std::remove_pointer_t<int*>, int>()
              << same<std::add_pointer_t<int&>, int*>() << same<std::add_const_t<int>, const int>()
              << same<std::add_lvalue_reference_t<int>, int&>() << same<std::add_rvalue_reference_t<int&>, int&>()
              << same<std::decay_t<const int&>, int>() << same<std::decay_t<int[3]>, int*>()
              << same<std::conditional_t<true, int, char>, int>() << same<std::conditional_t<false, int, char>, char>()
              << same<std::common_type_t<int, double, char>, double>() << same<std::make_unsigned_t<int>, unsigned>()
              << same<std::make_signed_t<unsigned long>, long>() << '\n';
}
)cpp", "=================\n"},
    {"OnlyForSomeTypes", Standard::Cpp11, std::nullopt, R"cpp(
#include <type_traits>
template <class T>
typename std::enable_if<std::is_integral<T>::value, const char*>::type kind(T) {
    return "whole";
}
template <class T>
typename std::enable_if<std::is_floating_point<T>::value, const char*>::type kind(T) {
    return "real";
}
template <class T, class = typename std::enable_if<std::is_class<T>::value>::type>
const char* kind(const T&) {
    return "class";
}
struct A {};
int main() {
    std::cout << kind(1) << ' ' << kind(2.5) << ' ' << kind(A()) << '\n';
}
)cpp", "whole real class\n"},
    {"ChoosingWithTheTypeOfAnAnswer", Standard::Cpp14, std::nullopt, R"cpp(
#include <type_traits>
#include <vector>
template <class T>
const char* name(std::true_type) {
    return "number";
}
template <class T>
const char* name(std::false_type) {
    return "other";
}
template <class T>
const char* describe(const T&) {
    return name<T>(std::is_arithmetic<T>());
}
template <class T>
const char* describe2(const T&) {
    return name<T>(typename std::is_arithmetic<T>::type{});
}
int main() {
    std::cout << describe(3) << describe(std::vector<int>()) << describe2('a') << std::true_type::value
              << std::integral_constant<int, 7>::value << std::integral_constant<int, 8>() << std::true_type{}()
              << '\n';
}
)cpp", "numberothernumber1781\n"},
    {"ATraitOfTheProgram", Standard::Cpp17, std::nullopt, R"cpp(
#include <string>
#include <type_traits>
#include <vector>
template <class T>
struct is_vector : std::false_type {};
template <class T>
struct is_vector<std::vector<T>> : std::true_type {};
template <class T>
inline constexpr bool is_vector_v = is_vector<T>::value;
template <class T, class = void>
struct has_size : std::false_type {};
template <class T>
struct has_size<T, std::void_t<decltype(std::declval<T>().size())>> : std::true_type {};
int main() {
    std::cout << is_vector_v<std::vector<int>> << is_vector_v<int> << has_size<std::string>::value
              << has_size<int>::value << has_size<std::vector<double>>::value << '\n';
}
)cpp", "10101\n"},
    {"ShortForms", Standard::Cpp17, Feature::IfConstexpr, R"cpp(
#include <type_traits>
struct A {
    A() = default;
    A(const A&) = delete;
    A(int) {}
};
struct B {
    B(int, double) {}
    B& operator=(const B&) = delete;
};
template <class T>
void show(T) {
    if constexpr (std::is_same_v<T, int>)
        std::cout << "int ";
    else if constexpr (std::is_pointer_v<T>)
        std::cout << "ptr ";
    else
        std::cout << "? ";
}
int main() {
    show(1);
    show("a");
    show(2.5);
    static_assert(std::is_same_v<std::decay_t<int&>, int>);
    std::cout << std::is_copy_constructible_v<A> << std::is_copy_constructible_v<B> << std::is_default_constructible_v<A> << std::is_default_constructible_v<B> << std::is_constructible_v<B, int, double> << std::is_constructible_v<B, A> << std::is_copy_assignable_v<B> << std::is_copy_assignable_v<int> << std::is_move_constructible_v<B> << std::is_invocable_v<int (*)(int), int> << std::is_invocable_v<int (*)(int), A> << std::conjunction_v<std::is_integral<int>, std::is_class<A>> << std::disjunction_v<std::is_integral<int>, std::is_class<A>> << std::negation_v<std::is_integral<int>> << '\n';
}
)cpp", "int ptr ? 01101001110110\n"},
    {"WhatACallGives", Standard::Cpp17, std::nullopt, R"cpp(
#include <string>
#include <type_traits>
int twice(int a) {
    return 2 * a;
}
template <class F, class... Args>
std::invoke_result_t<F, Args...> call(F f, Args... args) {
    return f(args...);
}
template <class F>
auto apply(F f) -> std::invoke_result_t<F, int> {
    return f(5);
}
int main() {
    auto join = [](std::string a, int b) { return a + std::to_string(b); };
    std::cout << call(twice, 4) << call(join, std::string("n"), 7) << apply([](int a) { return a * 1.5; }) << '\n';
}
)cpp", "8n77.5\n"},
    {"ReferencesOfEveryKind", Standard::Cpp11, std::nullopt, R"cpp(
#include <type_traits>
#include <utility>
template <class T>
const char* how(T&&) {
    return std::is_lvalue_reference<T>::value ? "L" : "R";
}
template <class T>
void const_or_not(T& x) {
    std::cout << (std::is_const<T>::value ? "const " : "plain ");
}
int main() {
    int a = 1;
    const int b = 2;
    std::cout << how(a) << how(b) << how(3) << how(std::move(a)) << ' ';
    const_or_not(a);
    const_or_not(b);
    std::cout << std::is_same<decltype((a)), int&>::value << std::is_same<decltype(a), int>::value
              << std::is_same<decltype(std::move(a)), int&&>::value << '\n';
}
)cpp", "LLRR plain const 111\n"},
    {"Cvref", Standard::Cpp20, Feature::Concepts, R"cpp(
#include <concepts>
#include <type_traits>
template <class T>
concept Number = std::is_arithmetic_v<std::remove_cvref_t<T>>;
template <Number T>
auto half(T&& x) {
    return x / 2;
}
template <class T>
T same(std::type_identity_t<T> a, T b) {
    return a + b;
}
int main() {
    const int a = 9;
    std::cout << half(a) << half(5.0) << same(1, 2.5) << '\n';
}
)cpp", "42.53.5\n"},
    {"MoreConcepts", Standard::Cpp20, Feature::ThreeWayComparison, R"cpp(
#include <concepts>
#include <string>
#include <vector>
struct Point {
    int x;
};
struct Equal {
    int x;
    bool operator==(const Equal&) const = default;
};
struct Only {
    Only(const Only&) = delete;
    Only& operator=(const Only&) = delete;
    Only() {}
};
struct Ordered {
    int x;
    auto operator<=>(const Ordered&) const = default;
};
template <std::totally_ordered T>
T largest(T a, T b) {
    return a < b ? b : a;
}
template <class F>
    requires std::predicate<F, int>
int count_if(const std::vector<int>& v, F f) {
    int n = 0;
    for (int x : v) n += f(x);
    return n;
}
template <std::invocable<int> F>
void twice(F f) {
    f(1);
    f(2);
}
int main() {
    std::cout << std::equality_comparable<int> << std::equality_comparable<Point> << std::equality_comparable<Equal> << std::copyable<Only> << std::copyable<Point> << std::movable<Only> << std::regular<Equal> << std::regular<Point> << std::semiregular<Point> << std::totally_ordered<Ordered> << std::totally_ordered<Equal> << std::default_initializable<Only> << std::constructible_from<std::string, const char*> << ' ';
    std::cout << largest(3, 8) << largest(std::string("a"), std::string("b"))
              << count_if({1, 2, 3, 4}, [](int x) { return x % 2 == 0; });
    twice([](int x) { std::cout << x; });
    std::cout << '\n';
}
)cpp", "1010101011011 8b212\n"},
    {"ManyAnswersAtOnce", Standard::Cpp17, Feature::FoldExpressions, R"cpp(
#include <type_traits>
template <class... Ts>
constexpr bool all_numbers = (std::is_arithmetic_v<Ts> && ...);
template <class T, class... Ts>
constexpr bool one_of = (std::is_same_v<T, Ts> || ...);
template <class... Ts>
std::enable_if_t<(std::is_integral_v<Ts> && ...), int> sum(Ts... xs) {
    return (xs + ... + 0);
}
double sum(double a, double b) {
    return a + b;
}
int main() {
    std::cout
        << all_numbers<
               int, double,
               char> << all_numbers<int, int*> << all_numbers<> << one_of<int, char, int> << one_of<int, char> << sum(1, 2, 3)
        << sum(1.5, 2.0) << '\n';
}
)cpp", "1011063.5\n"},
    {"NamesOfTheProgramLikeThoseOfTheLibrary", Standard::Cpp11, std::nullopt, R"cpp(
template <class T>
struct conditional {
    T value;
};
struct decay {
    int half;
};
template <class T>
bool is_same(T a, T b) {
    return a == b;
}
int main() {
    conditional<int> c = {4};
    decay d = {5};
    std::cout << c.value << d.half << is_same(1, 1) << '\n';
}
)cpp", "451\n"},
    {"IsInvocableRLooksAtWhatTheCallGives", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <type_traits>
int half(double x) {
    return static_cast<int>(x / 2);
}
int main() {
    std::cout
        << std::is_invocable_r_v<
               int, decltype(half),
               double> << std::is_invocable_r_v<void, decltype(half), int> << std::is_invocable_r_v<std::string, decltype(half), int> << std::is_invocable_r<int, decltype(half)>::value
        << std::is_invocable_r<long, int (*)(double), float>::value;
}
)cpp", "11001"},
};

const Mistake kMistakes[] = {
    {"ConstraintThatAsksForAnOperator", Standard::Cpp20, R"cpp(
template <class T>
concept Ordered = requires(T a, T b) { a < b; };
struct Cow {};
template <Ordered T>
T least(T a, T b) {
    return a < b ? a : b;
}
int main() {
    least(Cow(), Cow());
}
)cpp", DiagCode::ConstraintsNotSatisfied},
    {"ConstraintOfTheLibrary", Standard::Cpp20, R"cpp(
#include <concepts>
struct Cow {};
template <std::totally_ordered T>
T least(T a, T b) {
    return a < b ? a : b;
}
int main() {
    least(Cow(), Cow());
}
)cpp", DiagCode::ConstraintsNotSatisfied},
    {"NoFunctionForAType", Standard::Cpp11, R"cpp(
#include <string>
#include <type_traits>
template <class T>
typename std::enable_if<std::is_integral<T>::value, int>::type half(T x) {
    return x / 2;
}
int main() {
    half(std::string("a"));
}
)cpp", DiagCode::UnknownType},
    {"ATypeThatIsNotThere", Standard::Cpp11, R"cpp(
#include <type_traits>
int main() {
    std::enable_if<false, int>::type x = 1;
}
)cpp", DiagCode::UnknownType},
    {"ANameOfALaterStandard", Standard::Cpp11, R"cpp(
#include <type_traits>
int main() {
    return std::is_same_v<int, int>;
}
)cpp", DiagCode::LibraryRequiresStandard},
    {"ANameOfALaterStandardInC14", Standard::Cpp14, R"cpp(
#include <type_traits>
int main() {
    return std::is_same_v<int, int>;
}
)cpp", DiagCode::LibraryRequiresStandard},
    {"AShortFormInC11", Standard::Cpp11, R"cpp(
#include <type_traits>
int main() {
    std::remove_const_t<const int> a = 1;
    return a;
}
)cpp", DiagCode::LibraryRequiresStandard},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(TypeTraits, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(TypeTraits, Mistakes, testing::ValuesIn(kMistakes), row_name);
