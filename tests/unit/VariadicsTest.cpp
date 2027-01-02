/// @file VariadicsTest.cpp
/// @brief Tests of templates that take any number of arguments: packs, their expansion and folds.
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
    {"PrintEachArgument", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
void print() {
    std::cout << "end\n";
}
template <class T, class... Rest>
void print(T first, Rest... rest) {
    std::cout << first << ' ';
    print(rest...);
}
int main() {
    print(1, 2.5, "three", 'c');
    print();
}
)cpp", "1 2.5 three c end\nend\n"},
    {"SumOfAnyNumberOfValues", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
int sum() {
    return 0;
}
template <typename... Args>
int sum(int first, Args... rest) {
    return first + sum(rest...);
}
int main() {
    std::cout << sum(1, 2, 3, 4) << sum() << sum(5) << '\n';
}
)cpp", "1005\n"},
    {"LastOverloadIsForOne", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class T>
T biggest(T a) {
    return a;
}
template <class T, class... Ts>
T biggest(T a, Ts... more) {
    T b = biggest(more...);
    return a > b ? a : b;
}
int main() {
    std::cout << biggest(3, 9, 4) << biggest(7) << '\n';
}
)cpp", "97\n"},
    {"HowMany", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class... Ts>
int how_many(Ts... xs) {
    return sizeof...(Ts) * 10 + sizeof...(xs);
}
int main() {
    std::cout << how_many() << ' ' << how_many(1) << ' ' << how_many(1, 'a', "b") << '\n';
}
)cpp", "0 11 33\n"},
    {"PassThemOn", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
#include <utility>
struct Cow {
    int age;
    double weight;
    Cow(int a, double w) : age(a), weight(w) {}
};
template <class T, class... Args>
T make(Args&&... args) {
    return T(std::forward<Args>(args)...);
}
int add(int& a, int b) {
    a += b;
    return a;
}
template <class F, class... Args>
auto call(F f, Args&&... args) -> decltype(f(std::forward<Args>(args)...)) {
    return f(std::forward<Args>(args)...);
}
int main() {
    Cow c = make<Cow>(3, 2.5);
    int n = 1;
    int r = call(add, n, 4);
    std::cout << c.age << c.weight << n << r << '\n';
}
)cpp", "32.555\n"},
    {"AnArrayWithAllOfThem", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
#include <vector>
template <class... Ts>
int total(Ts... xs) {
    int all[] = {xs...};
    int s = 0;
    for (int x : all) {
        s += x;
    }
    return s;
}
template <class T, class... Ts>
std::vector<T> list(T x, Ts... xs) {
    return std::vector<T>{x, xs...};
}
int main() {
    std::vector<int> v = list(4, 5, 6);
    std::cout << total(1, 2, 3) << v.size() << v[2] << '\n';
}
)cpp", "636\n"},
    {"ChangeEachOne", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
int twice(int n) {
    return n * 2;
}
int add(int a, int b, int c) {
    return a * 100 + b * 10 + c;
}
template <class... Ts>
int doubled(Ts... xs) {
    return add(twice(xs)...);
}
template <class... Ts>
int plus_one(Ts... xs) {
    return add((xs + 1)...);
}
int main() {
    std::cout << doubled(1, 2, 3) << ' ' << plus_one(1, 2, 3) << '\n';
}
)cpp", "246 234\n"},
    {"ClassWithManyTypes", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class... Ts>
struct Tuple {};
template <class T, class... Rest>
struct Tuple<T, Rest...> {
    T first;
    Tuple<Rest...> rest;
    Tuple(T f, Rest... r) : first(f), rest(r...) {}
};
template <class... Ts>
struct Count {
    static const int value = sizeof...(Ts);
};
int main() {
    Tuple<int, char, double> t(1, 'b', 2.5);
    std::cout << t.first << t.rest.first << t.rest.rest.first << Count<int, char>::value << Count<>::value << '\n';
}
)cpp", "1b2.520\n"},
    {"ClassThatInheritsFromTheRest", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class... Ts>
struct Row;
template <>
struct Row<> {
    int size() const { return 0; }
};
template <class T, class... Ts>
struct Row<T, Ts...> : Row<Ts...> {
    T value;
    int size() const { return 1 + Row<Ts...>::size(); }
};
int main() {
    Row<int, int, char> r;
    r.value = 3;
    std::cout << r.size() << r.value << '\n';
}
)cpp", "33\n"},
    {"NumbersAsAPack", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <int... Ns>
struct Sum;
template <>
struct Sum<> {
    static const int value = 0;
};
template <int N, int... Ns>
struct Sum<N, Ns...> {
    static const int value = N + Sum<Ns...>::value;
};
template <int... Ns>
int biggest() {
    int all[] = {Ns...};
    int b = 0;
    for (int n : all) {
        if (n > b) {
            b = n;
        }
    }
    return b;
}
int main() {
    std::cout << Sum<1, 2, 3>::value << biggest<4, 8, 2>() << '\n';
}
)cpp", "68\n"},
    {"TypesGivenAndTypesFound", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class R, class... Ts>
R add(Ts... xs) {
    R all[] = {static_cast<R>(xs)...};
    R s = R();
    for (R x : all) {
        s += x;
    }
    return s;
}
int main() {
    std::cout << add<int>(1.5, 2.5) << ' ' << add<double>(1.5, 2.5) << ' ' << add<double, int>(1.5, 2.5) << '\n';
}
)cpp", "3 4 3.5\n"},
    {"ReferencesInAPack", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
void reset() {}
template <class T, class... Ts>
void reset(T& x, Ts&... xs) {
    x = T();
    reset(xs...);
}
template <class... Ts>
int length(const Ts&... xs) {
    int all[] = {static_cast<int>(sizeof(xs))...};
    int s = 0;
    for (int x : all) {
        s += x;
    }
    return s;
}
int main() {
    int a = 1;
    double b = 2;
    reset(a, b);
    std::cout << a << b << length(a, b) << '\n';
}
)cpp", "0012\n"},
    {"TupleOfAPack", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
#include <tuple>
template <class... Ts>
std::tuple<Ts...> pack(Ts... xs) {
    return std::tuple<Ts...>(xs...);
}
int main() {
    auto t = pack(1, 'b', 2.5);
    std::cout << std::get<0>(t) << std::get<1>(t) << std::get<2>(t) << '\n';
}
)cpp", "1b2.5\n"},
    {"DeduceAPackFromAClass", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class... Ts>
struct Types {};
template <class... Ts>
int count(Types<Ts...>) {
    return sizeof...(Ts);
}
template <class T, class... Ts>
T first(Types<T, Ts...>) {
    return T(65);
}
int main() {
    std::cout << count(Types<int, char>()) << count(Types<>()) << first(Types<char, int>()) << '\n';
}
)cpp", "20A\n"},
    {"AMemberFunctionWithAPack", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
#include <vector>
struct Animal {
    int legs;
    int age;
    Animal(int l, int a) : legs(l), age(a) {}
};
struct Farm {
    std::vector<Animal> all;
    template <class... Args>
    Animal& add(Args&&... args) {
        all.push_back(Animal(args...));
        return all.back();
    }
};
int main() {
    Farm f;
    f.add(4, 2);
    f.add(2, 1).age++;
    std::cout << f.all.size() << f.all[1].legs << f.all[1].age << '\n';
}
)cpp", "222\n"},
    {"FoldWithPlus", Standard::Cpp17, Feature::FoldExpressions, R"cpp(
template <class... Ts>
auto sum(Ts... xs) {
    return (xs + ...);
}
template <class... Ts>
auto minus(Ts... xs) {
    return (... - xs);
}
template <class... Ts>
auto minus_right(Ts... xs) {
    return (xs - ...);
}
int main() {
    std::cout << sum(1, 2, 3.5) << ' ' << minus(10, 3, 2) << ' ' << minus_right(10, 3, 2) << '\n';
}
)cpp", "6.5 5 9\n"},
    {"FoldWithAFirstValue", Standard::Cpp17, Feature::FoldExpressions, R"cpp(
template <class... Ts>
int sum(Ts... xs) {
    return (0 + ... + xs);
}
template <class... Ts>
void print(const Ts&... xs) {
    (std::cout << ... << xs) << '\n';
}
template <class... Ts>
int from_right(Ts... xs) {
    return (xs - ... - 1);
}
int main() {
    std::cout << sum() << sum(1, 2) << from_right(5, 2) << '\n';
    print(1, '-', "two", '-', 2.5);
}
)cpp", "034\n1-two-2.5\n"},
    {"FoldWithAComma", Standard::Cpp17, Feature::FoldExpressions, R"cpp(
#include <vector>
template <class T, class... Ts>
void push(std::vector<T>& v, Ts... xs) {
    (v.push_back(xs), ...);
}
template <class... Ts>
void print(Ts... xs) {
    ((std::cout << xs << ' '), ...);
    std::cout << '\n';
}
int main() {
    std::vector<int> v;
    push(v, 1, 2, 3);
    print(v.size(), v[0], v[2]);
    print();
}
)cpp", "3 1 3 \n\n"},
    {"FoldWithAndAndOr", Standard::Cpp17, Feature::FoldExpressions, R"cpp(
template <class... Ts>
bool all(Ts... xs) {
    return (xs && ...);
}
template <class... Ts>
bool any(Ts... xs) {
    return (... || xs);
}
template <class T, class... Ts>
bool is_one_of(T x, Ts... xs) {
    return ((x == xs) || ...);
}
int main() {
    std::cout << all() << all(true, false) << all(1, 2) << any() << any(false, true) << is_one_of(3, 1, 2, 3)
              << is_one_of('a', 'b') << '\n';
}
)cpp", "1010110\n"},
    {"FoldOverTypes", Standard::Cpp17, Feature::FoldExpressions, R"cpp(
#include <type_traits>
template <class... Ts>
constexpr int bytes() {
    return (sizeof(Ts) + ... + 0);
}
template <class T, class... Ts>
constexpr bool all_same = (std::is_same_v<T, Ts> && ...);
int main() {
    std::cout << bytes<char, int, double>() << bytes<>() << all_same<int, int, int> << all_same<int, char> << '\n';
}
)cpp", "13010\n"},
    {"APackInALambda", Standard::Cpp17, Feature::VariadicTemplates, R"cpp(
template <class... Ts>
int sum(Ts... xs) {
    auto add = [&] { return (0 + ... + xs); };
    return add();
}
int main() {
    auto count = [](auto... xs) { return sizeof...(xs); };
    auto total = [](auto first, auto... xs) { return (first + ... + xs); };
    std::cout << sum(1, 2, 3) << count(1, 'a') << total(1, 2, 3) << '\n';
}
)cpp", "626\n"},
    {"OverloadedWithVisit", Standard::Cpp17, Feature::VariadicTemplates, R"cpp(
#include <string>
#include <variant>
template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};
template <class... Ts>
overloaded(Ts...) -> overloaded<Ts...>;
int main() {
    std::variant<int, std::string> v = 3;
    auto show = overloaded{[](int n) { std::cout << "int " << n << '\n'; },
                           [](const std::string& s) { std::cout << "text " << s << '\n'; }};
    std::visit(show, v);
    v = std::string("hi");
    std::visit(show, v);
}
)cpp", "int 3\ntext hi\n"},
    {"ClassesAsAPackOfBases", Standard::Cpp17, Feature::VariadicTemplates, R"cpp(
struct Walks {
    void walk() const { std::cout << "walk "; }
};
struct Swims {
    void swim() const { std::cout << "swim "; }
};
template <class... Skills>
struct Animal : Skills... {};
int main() {
    Animal<Walks, Swims> duck;
    duck.walk();
    duck.swim();
    std::cout << '\n';
}
)cpp", "walk swim \n"},
    {"ConceptsWithAPack", Standard::Cpp20, Feature::VariadicTemplates, R"cpp(
#include <concepts>
template <std::integral... Ts>
int sum(Ts... xs) {
    return (0 + ... + xs);
}
template <class... Ts>
    requires(sizeof...(Ts) > 1)
int many(Ts...) {
    return sizeof...(Ts);
}
int add(std::integral auto... xs) {
    return (xs + ...);
}
int main() {
    std::cout << sum(1, 2L, 'a') << many(1, 2) << add(1, 2) << '\n';
}
)cpp", "10023\n"},
    {"TupleMadeByHand", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class... Ts>
struct Tuple;
template <>
struct Tuple<> {};
template <class T, class... Rest>
struct Tuple<T, Rest...> : Tuple<Rest...> {
    T value;
    Tuple(const T& v, const Rest&... rest) : Tuple<Rest...>(rest...), value(v) {}
};
template <int I, class T>
struct Element;
template <class T, class... Rest>
struct Element<0, Tuple<T, Rest...>> {
    typedef T type;
    static T get(const Tuple<T, Rest...>& t) { return t.value; }
};
template <int I, class T, class... Rest>
struct Element<I, Tuple<T, Rest...>> {
    typedef typename Element<I - 1, Tuple<Rest...>>::type type;
    static type get(const Tuple<T, Rest...>& t) { return Element<I - 1, Tuple<Rest...>>::get(t); }
};
int main() {
    Tuple<int, char, double> t(1, 'b', 2.5);
    std::cout << Element<0, Tuple<int, char, double>>::get(t) << Element<1, Tuple<int, char, double>>::get(t)
              << Element<2, Tuple<int, char, double>>::get(t) << '\n';
}
)cpp", "1b2.5\n"},
    {"FunctionWrapperByHand", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class F>
struct Call;
template <class R, class... Args>
struct Call<R(Args...)> {
    R (*f)(Args...);
    R operator()(Args... args) const { return f(args...); }
};
int add(int a, int b) {
    return a + b;
}
void hi() {
    std::cout << "hi";
}
int main() {
    Call<int(int, int)> c = {add};
    Call<void()> d = {hi};
    std::cout << c(2, 3);
    d();
    std::cout << '\n';
}
)cpp", "5hi\n"},
    {"EmplaceInAContainer", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
#include <string>
#include <utility>
#include <vector>
struct Cow {
    std::string name;
    int age;
    Cow(const std::string& n, int a) : name(n), age(a) {}
};
template <class T, class... Args>
T& add(std::vector<T>& v, Args&&... args) {
    v.push_back(T(std::forward<Args>(args)...));
    return v.back();
}
int main() {
    std::vector<Cow> herd;
    add(herd, "Lola", 3);
    std::string n = "Pepa";
    add(herd, n, 5).age++;
    std::cout << herd[0].name << herd[1].name << herd[1].age << n << '\n';
}
)cpp", "LolaPepa6Pepa\n"},
    {"FactoryWithUniquePtr", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
#include <memory>
#include <string>
struct Tool {
    std::string name;
    int size;
    double weight;
    bool sharp;
    Tool(std::string n, int s, double w, bool x) : name(n), size(s), weight(w), sharp(x) {}
};
template <class T, class... Args>
std::unique_ptr<T> build(Args... args) {
    return std::unique_ptr<T>(new T(args...));
}
int main() {
    auto t = build<Tool>("saw", 3, 2.5, true);
    std::cout << t->name << t->size << t->weight << t->sharp << '\n';
}
)cpp", "saw32.51\n"},
    {"MaxOfMany", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class T>
T biggest(T a) {
    return a;
}
template <class T, class... Ts>
T biggest(T a, Ts... rest) {
    T other = biggest(rest...);
    return a > other ? a : other;
}
int main() {
    std::cout << biggest(3, 9, 4) << biggest(2.5) << biggest('a', 'z', 'c', 'b') << '\n';
}
)cpp", "92.5z\n"},
    {"AllAndAnyWithFolds", Standard::Cpp17, Feature::FoldExpressions, R"cpp(
template <class... Ts>
bool all(Ts... xs) {
    return (... && xs);
}
template <class... Ts>
bool any(Ts... xs) {
    return (xs || ...);
}
template <class T, class... Ts>
bool is_one_of(T x, Ts... options) {
    return ((x == options) || ...);
}
template <class... Ts>
int count_true(Ts... xs) {
    return (0 + ... + (xs ? 1 : 0));
}
int main() {
    std::cout << all(true, 1, 'a') << all(true, 0) << any(0, 0) << any(0, 3) << is_one_of(3, 1, 2, 3)
              << is_one_of('x', 'a') << count_true(1, 0, 5) << all() << any() << '\n';
}
)cpp", "100110210\n"},
    {"FoldWithALambdaForEach", Standard::Cpp17, Feature::FoldExpressions, R"cpp(
#include <string>
template <class F, class... Ts>
void each(F f, Ts... xs) {
    (f(xs), ...);
}
int main() {
    int n = 0;
    each([&](auto x) { std::cout << ++n << x << ' '; }, 1, "two", 3.5);
    each([](int) {});
    std::cout << n << '\n';
}
)cpp", "11 2two 33.5 3\n"},
    {"LambdaWithManyArguments", Standard::Cpp14, std::nullopt, R"cpp(
int main() {
    auto count = [](auto... xs) { return sizeof...(xs); };
    auto sum3 = [](auto a, auto... rest) {
        int all[] = {a, rest...};
        int s = 0;
        for (int x : all) s += x;
        return s;
    };
    std::cout << count() << count(1, 'a', 2.5) << sum3(1, 2, 3) << '\n';
}
)cpp", "036\n"},
    {"CaptureOfAPack", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class... Ts>
int later(Ts... xs) {
    auto f = [xs...]() {
        int all[] = {xs...};
        int s = 0;
        for (int x : all) s += x;
        return s;
    };
    auto g = [&] { return f() + int(sizeof...(xs)); };
    return g();
}
int main() {
    std::cout << later(1, 2, 3) << '\n';
}
)cpp", "9\n"},
    {"NumbersAtCompileTime", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <int... Ns>
struct Numbers {
    static constexpr int count = sizeof...(Ns);
    static int at(int i) {
        const int all[] = {Ns...};
        return all[i];
    }
};
template <int N, int... Rest>
struct Count {
    typedef typename Count<N - 1, N - 1, Rest...>::type type;
};
template <int... Rest>
struct Count<0, Rest...> {
    typedef Numbers<Rest...> type;
};
int main() {
    typedef Count<4>::type First;
    std::cout << First::count << First::at(0) << First::at(3) << Numbers<7, 8>::at(1) << '\n';
}
)cpp", "4038\n"},
    {"VisitorWithTheBaseSOperators", Standard::Cpp17, std::nullopt, R"cpp(
#include <string>
#include <variant>
template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};
template <class... Ts>
overloaded(Ts...) -> overloaded<Ts...>;
int main() {
    std::variant<int, double, std::string> v = 2.5;
    auto name =
        overloaded{[](int) { return "int"; }, [](double) { return "double"; }, [](const auto&) { return "other"; }};
    std::cout << std::visit(name, v);
    v = 1;
    std::cout << std::visit(name, v);
    v = std::string("x");
    std::cout << std::visit(name, v) << name(1.5) << '\n';
}
)cpp", "doubleintotherdouble\n"},
    {"RecursionWithConstexprIfAndPacks", Standard::Cpp17, Feature::IfConstexpr, R"cpp(
template <class T, class... Ts>
void print(T first, Ts... rest) {
    std::cout << first;
    if constexpr (sizeof...(rest) > 0) {
        std::cout << ", ";
        print(rest...);
    } else {
        std::cout << '\n';
    }
}
int main() {
    print(1, 2.5, 'c');
    print("one");
}
)cpp", "1, 2.5, c\none\n"},
    {"ConceptOverAPack", Standard::Cpp20, Feature::Concepts, R"cpp(
#include <concepts>
template <class T, class... Options>
concept OneOf = (std::same_as<T, Options> || ...);
template <OneOf<int, double> T>
T half(T x) {
    return x / 2;
}
template <std::integral... Ts>
int total(Ts... xs) {
    return (0 + ... + xs);
}
template <class... Ts>
    requires(std::same_as<Ts, int> && ...)
int ints(Ts...) {
    return sizeof...(Ts);
}
int main() {
    std::cout << half(5) << half(5.0) << total(1, 'a', true) << ints(1, 2, 3) << '\n';
}
)cpp", "22.5993\n"},
    {"PerfectForwardingOfAPack", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
#include <string>
#include <utility>
void take(std::string& s) {
    std::cout << "L" << s;
}
void take(std::string&& s) {
    std::cout << "R" << s;
}
template <class... Ts>
void pass(Ts&&... xs) {
    int order[] = {(take(std::forward<Ts>(xs)), 0)...};
    (void)order;
}
int main() {
    std::string a = "a";
    pass(a, std::string("b"), std::move(a));
    std::cout << '\n';
}
)cpp", "LaRbRa\n"},
    {"AnOperatorFoundByTheClassOfAnArgumentInAPack", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
namespace farm {
template <class... Ts>
struct Row {
    int n;
};
struct Cow {
    int age;
};
template <class... Ts>
int total(const Row<Ts...>& r) {
    return r.n + sizeof...(Ts);
}
int years(const Cow& c) {
    return c.age;
}
template <class T>
struct Box {
    T value;
};
template <class T>
int open(const Box<T>& b) {
    return years(b.value);
}
}  // namespace farm
namespace other {
struct Sheep {
    int age;
};
int count_legs(const farm::Box<Sheep>& b) {
    return b.value.age * 4;
}
int pairs(const farm::Row<Sheep, int>& r) {
    return r.n * 2;
}
}  // namespace other
int main() {
    farm::Row<int, char> r = {5};
    farm::Box<farm::Cow> b = {{3}};
    farm::Box<other::Sheep> s = {{2}};
    farm::Row<other::Sheep, int> w = {9};
    std::cout << total(r) << open(b) << count_legs(s) << pairs(w) << '\n';
}
)cpp", "73818\n"},
    {"DefaultTypesOfEveryKind", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class T, class U = const T*, class V = T&, class W = T const>
struct S {
    U p;
    W c;
    void set(V v, T x) { v = x; }
};
template <class T, typename = T*, class... Rest>
struct R {
    int n = sizeof...(Rest);
};
int main() {
    int a = 5;
    S<int> s = {&a, 7};
    s.set(a, 6);
    std::cout << *s.p << s.c << R<int>().n << R<int, char, char, int>().n << '\n';
}
)cpp", "6702\n"},
    {"APackThatUsesWhatTheLambdaCaptured", Standard::Cpp17, Feature::FoldExpressions, R"cpp(
template <class F, class... Ts>
void each(F f, Ts... xs) {
    (f(xs), ...);
}
int main() {
    int offset = 10, total = 0;
    auto add = [&](auto... xs) { ((total += xs + offset), ...); };
    add(1, 2);
    each([&, offset](int x) { total += x * offset; }, 1, 2);
    auto sum = [=](auto... xs) { return (xs + ... + offset); };
    std::cout << total << ' ' << sum(1, 2) << '\n';
}
)cpp", "53 13\n"},
};

const Mistake kMistakes[] = {
    {"PackWithoutDots", Standard::Cpp11, R"cpp(
void show(int) {}
template <class... Ts>
void all(Ts... xs) {
    show(xs);
}
int main() {
    all(1, 2);
}
)cpp", DiagCode::PackNotExpanded},
    {"PackOfTypesWithoutDots", Standard::Cpp11, R"cpp(
template <class... Ts>
struct Row {
    Ts value;
};
int main() {
    Row<int> r;
}
)cpp", DiagCode::PackNotExpanded},
    {"PackWithoutDotsInATemplateThatNobodyUses", Standard::Cpp11, R"cpp(
template <class... Ts>
int all(Ts... xs) {
    return xs + 1;
}
int main() {
    return 0;
}
)cpp", DiagCode::PackNotExpanded},
    {"DotsAfterAVariable", Standard::Cpp11, R"cpp(
void show(int) {}
int main() {
    int x = 1;
    show(x...);
}
)cpp", DiagCode::NothingToExpand},
    {"DotsAfterAVariableInATemplate", Standard::Cpp11, R"cpp(
void show(int) {}
template <class... Ts>
void all(int x, Ts... xs) {
    show(x...);
}
int main() {
    all(1, 2);
}
)cpp", DiagCode::NothingToExpand},
    {"PacksOfDifferentSizes", Standard::Cpp11, R"cpp(
template <class... Ts>
struct Row {};
template <class... As, class... Bs>
int zip(Row<As...>, Row<Bs...>) {
    int all[] = {int(sizeof(As) + sizeof(Bs))...};
    return all[0];
}
int main() {
    return zip(Row<int, int>(), Row<char>());
}
)cpp", DiagCode::PackSizesDiffer},
    {"FoldOfNothing", Standard::Cpp17, R"cpp(
template <class... Ts>
int sum(Ts... xs) {
    return (xs + ...);
}
int main() {
    return sum();
}
)cpp", DiagCode::EmptyFold},
    {"TooFewValuesForAPack", Standard::Cpp11, R"cpp(
template <class T, class... Ts>
T first(T a, Ts...) {
    return a;
}
int main() {
    first();
}
)cpp", DiagCode::TemplateDeduction},
    {"PackThatIsNotTheLast", Standard::Cpp11, R"cpp(
template <class... Ts, class T>
struct Bad {};
int main() {
    Bad<int, int> b;
}
)cpp", DiagCode::TemplateDeduction},
    {"AMistakeInAFunctionWhoseTypeItSaysIsToldOnce", Standard::Cpp11, R"cpp(
#include <iostream>
template <class... Args>
auto total(Args... args) -> decltype(0) {
    return (args + ... + 0);
}
int main() {
    std::cout << total(1, 2) << total(3);
}
)cpp", DiagCode::FeatureRequiresStandard},
    {"NothingIsSaidOfWhatAFunctionWithMistakesReturns", Standard::Cpp17, R"cpp(
#include <iostream>
template <class... Args>
auto total(Args... args) {
    return (args + ... + missing);
}
int main() {
    std::cout << total(1, 2) << total(3);
}
)cpp", DiagCode::UnknownIdentifier},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Variadics, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Variadics, Mistakes, testing::ValuesIn(kMistakes), row_name);
