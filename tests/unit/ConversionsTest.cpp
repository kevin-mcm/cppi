/// @file ConversionsTest.cpp
/// @brief Tests of how a value becomes one of another type.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramTable.hpp"

using namespace cppi;
using cppi_test::Fault;
using cppi_test::Faults;
using cppi_test::Mistake;
using cppi_test::Mistakes;
using cppi_test::row_name;
using cppi_test::Sample;
using cppi_test::Samples;

namespace {

// clang-format off: each program is formatted on its own
const Sample kSamples[] = {
    {"ATemplateOfAClassIsCalledThroughTheClass", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
struct Math {
    template <class T>
    static T twice(T x) {
        return x + x;
    }
    template <class T>
    T plus(T x) const {
        return x + one;
    }
    int one;
};
struct More : Math {
    template <class T>
    T plus(T x) const {
        return Math::plus(x) + 10;
    }
};
template <class M>
int use(int n) {
    return M::twice(n);
}
int main() {
    std::cout << Math::twice(4) << Math::twice(1.5) << Math::twice<int>(2.5) << use<Math>(6) << ' ';
    More m;
    m.one = 1;
    std::cout << m.plus(5) << More::twice(std::string("ab"));
}
)cpp", "83412 16abab"},
    {"AnObjectTakesWhatConvertsToItsClass", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <string>
struct Meters {
    double value;
    Meters(double v) : value(v) {}
};
struct Feet {
    double value;
    operator Meters() const { return Meters(value * 0.5); }
};
struct Any {
    int size;
    template <class T>
    Any(const T& x) : size(sizeof(x)) {}
};
struct Base {
    int b = 1;
};
struct Derived : Base {
    int d = 2;
};
struct Plain {
    int x, y;
};
int main() {
    Meters m = 1.5;
    m = 4;
    std::cout << m.value;
    m = 2.5;
    std::cout << m.value;
    Feet f;
    f.value = 9;
    m = f;
    std::cout << m.value << ' ';
    Any a = 'c';
    a = 3.5;
    std::cout << a.size;
    a = 7;
    std::cout << a.size << ' ';
    Derived d;
    d.b = 8;
    Base b;
    b = d;
    std::cout << b.b;
    Plain p = {1, 2};
    p = {3, 4};
    std::cout << p.x << p.y;
    Meters* q = &m;
    *q = 6;
    std::cout << m.value;
    Meters list[2] = {1.0, 2.0};
    list[1] = 7.5;
    std::cout << list[1].value;
}
)cpp", "42.54.5 84 83467.5"},
    {"ConstCast", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
struct Counter {
    int n;
    Counter() : n(0) {}
    int next() const {
        Counter* self = const_cast<Counter*>(this);
        return ++self->n;
    }
};
void fill(const int* p) {
    *const_cast<int*>(p) = 9;
}
void change(const int& r) {
    const_cast<int&>(r) = 4;
}
int main() {
    Counter c;
    c.next();
    std::cout << c.next();
    int x = 1;
    fill(&x);
    std::cout << x;
    change(x);
    std::cout << x;
    int y = 2;
    const int* p = const_cast<const int*>(&y);
    std::cout << *p;
}
)cpp", "2942"},
    {"BracesThatCannotBeAListOfElements", Standard::Cpp11, std::nullopt, R"cpp(
#include <initializer_list>
#include <iostream>
#include <string>
struct Point {
    int x, y;
};
struct Bag {
    int total;
    Bag() : total(0) {}
    void add(const Point& p) { total += p.x * 10 + p.y; }
    void add(std::initializer_list<Point> many) {
        for (const Point& p : many) total += p.x + p.y;
        total += 1000;
    }
};
void tell(const std::string& s) {
    std::cout << s;
}
void tell(std::initializer_list<int> v) {
    std::cout << v.size();
}
int main() {
    Bag b;
    b.add({1, 2});
    std::cout << b.total << ' ';
    b.add({{1, 2}, {3, 4}});
    std::cout << b.total << ' ';
    tell({1, 2, 3});
    tell({"text"});
    tell({});
}
)cpp", "12 1022 3text0"},
    {"AReferenceToWhatConvertsToItsClass", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <utility>
#include <vector>
struct Meters {
    double value;
    Meters(double v) : value(v) {}
};
int main() {
    const Meters& m = 2.5;
    std::cout << m.value;
    const std::string& s = "text";
    std::cout << s.size();
    std::vector<std::pair<const int, int>> v;
    v.emplace_back(1, 2);
    for (const std::pair<int, int>& p : v) std::cout << p.first << p.second;
    std::pair<char, int> c('a', 3);
    const std::pair<int, long>& d = c;
    std::cout << d.first << d.second;
}
)cpp", "2.5412973"},
    {"PointersToFunctionsThatReturnAReference", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <iostream>
#include <string>
struct Cow {
    int milk;
    Cow& feed(int n) {
        milk += n;
        return *this;
    }
};
int total = 5;
int& get() {
    return total;
}
const std::string& longer(const std::string& a, const std::string& b) {
    return a.size() < b.size() ? b : a;
}
Cow& milk(Cow& c) {
    --c.milk;
    return c;
}
Cow& apply(Cow& c, Cow& (*f)(Cow&)) {
    return f(c);
}
typedef int& (*Getter)();
struct Table {
    Getter g;
};
int main() {
    int& (*p)() = get;
    p() = 7;
    std::cout << total << p();
    (*p)() += 2;
    std::cout << total;
    const std::string& (*q)(const std::string&, const std::string&) = &longer;
    std::string a = "hay", b = "corn";
    std::cout << q(a, b) << q(a, b).size();
    Cow c{3};
    apply(c, milk).feed(4);
    std::cout << c.milk;
    Table t = {get};
    t.g() = 1;
    std::cout << total;
    Cow& (*all[])(Cow&) = {milk, milk};
    for (auto f : all) f(c);
    std::cout << c.milk << all[0](c).milk;
}
)cpp", "779corn46143"},
    {"TSetsTo0WhatTheProgramDoesNotWrite", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
struct P {
    int x;
    int y;
    P() = default;
    P(int a, int b) : x(a), y(b) {}
};
struct Base {
    int n;
    int* p;
    Base() = default;
    Base(const Base&) = delete;
};
struct D : Base {
    int z;
    D() : Base(), z(1) {}
};
struct Shape {
    virtual ~Shape() = default;
    virtual int id() const { return 1; }
    int sides;
};
struct Square : Shape {
    Square() : Shape() {}
    int id() const override { return sides + 4; }
};
struct Q {
    int a;
    P p;
    Q() : a(), p() {}
};
int main() {
    P* p = new P();
    std::cout << p->x << p->y;
    delete p;
    P q = P();
    std::cout << q.x << P().y << P{}.x;
    P r{};
    std::cout << r.x;
    D d;
    std::cout << d.n << (d.p == nullptr) << d.z;
    Q k;
    std::cout << k.a << k.p.x;
    P* many = new P[3]();
    std::cout << many[2].y;
    delete[] many;
    Square s;
    const Shape& shape = s;
    std::cout << shape.id();
}
)cpp", "0000000110004"},
    {"TypesOfSeveralWordsAsFunctions", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
int main() {
    int x = 300;
    double d = -2.9;
    std::cout << short(70000) << ' ' << long(d) << ' ' << unsigned(-1) << ' ' << signed(x) << ' ' << short(x) + 1 << ' '
              << sizeof(long);
    long y = long(x) * 2;
    if (unsigned(x) > 5u) std::cout << y;
}
)cpp", "4464 -2 4294967295 300 301 8600"},
    {"AConstantOfAClassThroughAnObject", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
struct Box {
    enum Size { Small, Big = 7 };
    enum { none = -1 };
    static const int kMax = 5;
    int at;
};
int main() {
    Box b;
    b.at = 2;
    const Box* p = &b;
    std::cout << b.none << p->none << b.Big << p->kMax << (b.at == b.Big);
}
)cpp", "-1-1750"},
    {"AnExplicitConstructorWhenItIsAskedFor", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
struct Box {
    int n;
    explicit Box(int x) : n(x) {}
    Box(double d) : n(-1) {}
    Box(const Box& o) : n(o.n + 100) {}
};
int take(Box b) {
    return b.n;
}
int main() {
    Box a(3);
    Box b{4};
    Box c = Box(5);
    Box d = 6;
    Box e = a;
    std::cout << a.n << ' ' << b.n << ' ' << c.n << ' ' << d.n << ' ' << e.n << ' ' << take(7) << ' '
              << take(static_cast<Box>(8));
    Box f[] = {1, 2};
    std::cout << f[0].n;
}
)cpp", "3 4 5 -1 103 -1 8-1"},
    {"TypesAsFunctionsInConditionsAndWithoutAValue", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
int main() {
    double x = 3.7;
    int n = 0;
    if (unsigned(x) > 2u) n += 1;
    while (long(x) < 5) {
        x += 1;
        n += 10;
    }
    for (int i = 0; short(x) > 3 && i < 2; ++i) n += 100;
    switch (long(x)) {
        case 5: n += 1000;
    }
    if (n > 0 && unsigned(n) > 7u) n += 10000;
    std::cout << n << int() << double() << bool() << (char() == 0) << long() + 1;
    n > 0 ? void(n = 4) : void();
    std::cout << n;
}
)cpp", "11221000114"},
    {"PointersToVoid", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
struct Animal {
    int legs;
    virtual ~Animal() {}
};
struct Cow : Animal {
    int milk;
    Cow() {
        legs = 4;
        milk = 7;
    }
};
int which(const void* p) {
    return 1;
}
int which(bool b) {
    return 2;
}
int base(const Animal* a) {
    return 3;
}
int base(const void* p) {
    return 4;
}
void set(void* to, int kind) {
    if (kind == 0)
        *static_cast<int*>(to) = 5;
    else
        *static_cast<double*>(to) = 2.5;
}
int main() {
    int x = 1;
    double d = 1;
    set(&x, 0);
    set(&d, 1);
    std::cout << x << d << ' ';
    void* p = &x;
    const void* q = p;
    std::cout << (p == &x) << (q == p) << (&d != p) << *static_cast<const int*>(q) << *(int*)p << ' ';
    Cow c;
    void* any = &c;
    std::cout << static_cast<Cow*>(any)->milk << which(&x) << base(&c) << ' ';
    p = 0;
    std::cout << (p == 0) << !p << (p ? 'y' : 'n');
    const char* s = "text";
    const void* t = s;
    std::cout << static_cast<const char*>(t);
    void* all[2] = {&x, &d};
    std::cout << *static_cast<double*>(all[1]);
    void (*f)(void*, int) = set;
    f(all[0], 0);
    std::cout << x;
}
)cpp", "52.5 11155 713 11ntext2.55"},
    {"ValuesThatAreThrownAway", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
int called = 0;
int next() {
    return ++called;
}
struct Loud {
    int n;
    ~Loud() { std::cout << '~' << n; }
};
Loud make(int n) {
    return Loud{n};
}
int main() {
    for (int i = 0; i < 3; ++i) {
        (void)next();
        0, void(next());
        static_cast<void>(called);
        (void)i;
        i == 1 ? void() : (void)next();
    }
    std::cout << called << ' ';
    (void)make(1);
    std::cout << '|';
    int x = 0;
    (void)(x = 5);
    (void)x++;
    std::cout << x;
    x > 3 ? (void)(std::cout << "big") : void();
}
)cpp", "8 ~1|6big"},
    {"AnAliasOfATemplateCreatesATemporary", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <vector>
template <class T>
using List = std::vector<T>;
template <class T>
using Number = T;
template <class T>
struct Box {
    T value;
    Box(T v) : value(v) {}
};
template <class T>
using BoxOf = Box<T>;
int main() {
    std::cout << List<int>(3, 7).size() << Number<int>(3.9) << BoxOf<int>(4).value << List<int>{5, 6}[1]
              << Number<double>(2) / 4;
}
)cpp", "33460.5"},
    {"ATemplateForArraysIsChosenBeforeOneForAnything", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <vector>
template <class C>
auto first(C& c) {
    return c.begin();
}
template <class T, int N>
T* first(T (&a)[N]) {
    return a;
}
template <class T>
int kind(const T&) {
    return 1;
}
template <class T, int N>
int kind(const T (&)[N]) {
    return 2;
}
template <class T>
int kind(const std::vector<T>&) {
    return 3;
}
int main() {
    int raw[] = {4, 2};
    std::vector<int> v{9};
    std::cout << *first(raw) << *first(v) << kind(raw) << kind(v) << kind(5);
}
)cpp", "49231"},
    {"ConstantFunctionsWithReferences", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
constexpr const int& larger(const int& a, const int& b) {
    return a < b ? b : a;
}
constexpr double half(const double& x) {
    return x / 2;
}
template <class T>
constexpr const T& limit(const T& x, const T& low, const T& high) {
    return x < low ? low : high < x ? high : x;
}
constexpr int sum(const int& a, const int& b) {
    int s = 0;
    for (int i = a; i <= b; ++i) s += i;
    return s;
}
constexpr int k = larger(3, 9);
static_assert(limit(15, 0, 10) == 10, "");
int main() {
    int a[larger(2, 3)] = {1, 2, 3};
    constexpr double h = half(5);
    constexpr int s = sum(k, larger(k, 11));
    std::cout << k << a[2] << h << s << limit(k, 1, 4);
}
)cpp", "932.5304"},
    {"MembersOfATemplateThatDecideWhatTheyReturn", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <vector>
template <class T>
struct Cell {
    T x;
    auto get() const { return x; }
    auto twice() { return get() * 2; }
    auto& place() { return x; }
    decltype(auto) same() { return place(); }
    auto self() { return *this; }
    auto count() {
        int n = 0;
        for (int i = 0; i < 3; ++i) n += helper(i);
        return n;
    }
    auto helper(int i) { return i + twice(); }
};
template <class T>
int use(T s) {
    return s.twice() + s.self().get();
}
template <class T>
auto chain(T t) {
    return use(t) + 1;
}
template <class T>
auto down(T n) {
    if (n == 0) return 0;
    return 1 + down(n - 1);
}
int main() {
    Cell<int> s{4};
    std::cout << s.twice() << use(s) << chain(s) << s.count() << down(5);
    s.same() = 7;
    std::cout << s.get();
    auto* f = &chain<Cell<int>>;
    std::cout << f(s);
}
)cpp", "81213275722"},
    {"TheArrayIsTheNarrowest", Standard::Cpp20, std::nullopt, R"cpp(
#include <iostream>
template <class C>
int a(C& c) {
    return 1;
}
template <class T, int N>
int a(T (&x)[N]) {
    return 2;
}
template <class C>
int b(const C& c) {
    return 1;
}
template <class T, int N>
int b(const T (&x)[N]) {
    return 2;
}
template <class C>
int c(C& c) {
    return 1;
}
template <class T>
int c(T (&x)[2]) {
    return 2;
}
template <class C>
int d(C& c) {
    return 1;
}
template <class C>
int d(const C& c) {
    return 2;
}
template <class T, unsigned long N>
int d(T (&x)[N]) {
    return 3;
}
int main() {
    int raw[] = {1, 2};
    std::cout << a(raw) << b(raw) << c(raw) << d(raw);
    const int k[] = {1};
    std::cout << a(k) << b(k) << d(k);
}
)cpp", "2223223"},
    {"TheMostSpecializedOfTwoReferences", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <vector>
template <class T>
int a(T&) {
    return 1;
}
template <class T>
int a(const T&) {
    return 2;
}
template <class T>
int b(T&&) {
    return 1;
}
template <class T>
int b(const T&) {
    return 2;
}
template <class T>
int b(T*&) {
    return 3;
}
template <class T>
int c(const T&) {
    return 1;
}
template <class T>
int c(const std::vector<T>&) {
    return 2;
}
template <class T>
int c(std::vector<T>&) {
    return 3;
}
template <class T>
int d(T* const&) {
    return 1;
}
template <class T>
int d(const T&) {
    return 2;
}
template <class T>
int e(T&, const std::vector<T>&) {
    return 1;
}
template <class T, class V>
int e(T&, const V&) {
    return 2;
}
int main() {
    int x = 1;
    const int k = 2;
    int* p = &x;
    std::vector<int> v;
    const std::vector<int> w;
    std::cout << a(x) << a(k) << a(3) << b(x) << b(k) << b(3) << b(p) << c(v) << c(w) << c(x) << d(p) << d(&x) << d(x)
              << e(x, v) << e(x, k) << e(x, w);
}
)cpp", "1221213321112121"},
    {"ArgumentsThatCanBeATypeOrAValue", Standard::Cpp20, Feature::Concepts, R"cpp(
#include <iostream>
#include <type_traits>
template <class A, class B>
constexpr bool one() {
    return true;
}
template <int N, class B>
constexpr int number() {
    return N;
}
template <class T>
struct Box {
    T v;
    typedef T type;
};
template <class T>
concept Small = sizeof(T) < 5;
struct Ring {
    int size;
};
template <class K, class H, int N>
struct Table {
    Ring ring_;
    static const int kSide = 7;
    int add(const int* same) {
        const bool after = same != 0 && Small<K> && one<H, Box<K>>() && ring_.size <= 20;
        const int n = same != 0 && number<N, Box<H>>() > 3 && ring_.size <= 20 ? number<N, H>() : 0;
        return after * 100 + n * 10 +
               (same != 0 && one<Box<K>, Box<H>>() && number<Table::kSide, K>() == 7 && ring_.size > 1);
    }
};
int main() {
    int x = 1;
    Table<int, double, 6> t;
    t.ring_.size = 3;
    std::cout << t.add(&x) << (x == 1 && std::is_same<int, Box<int>::type>::value && x <= 2);
}
)cpp", "1611"},
    {"WhatAReferenceRefersToIsWhatConverts", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <type_traits>
struct Base {};
struct Derived : Base {};
int main() {
    std::cout
        << std::is_convertible_v<
               const char(&)[5],
               std::
                   string> << std::is_convertible_v<const char*, std::string> << std::is_convertible_v<const char*, int> << std::is_convertible_v<int&, double> << std::is_convertible_v<const int&, int&> << std::is_convertible_v<int&, const int&> << std::is_convertible_v<int&&, int&> << std::is_convertible_v<Derived&, Base&> << std::is_convertible_v<const Derived&, Base&> << std::is_convertible_v<Derived*, Base*> << std::is_convertible_v<Base*, Derived*> << std::is_convertible_v<std::string, int>;
}
)cpp", "110101010100"},
    {"ATemplateThatTakesWhatBecomesItsType", Standard::Cpp20, Feature::Concepts, R"cpp(
#include <iostream>
#include <string>
#include <type_traits>
template <class A>
struct Box {
    A held;
    Box() {}
    Box(const A& a) : held(a) {}
    template <class T>
        requires(std::is_convertible_v<const T&, A>)
    Box(const T& t) : held(t) {}
};
int main() {
    Box<std::string> b;
    b = "text";
    Box<std::string> c = "other";
    std::cout << b.held << c.held;
}
)cpp", "textother"},
    {"AConstantIsTheDefaultOfATemplate", Standard::Cpp11, Feature::Constexpr, R"cpp(
#include <iostream>
const unsigned long all = -1;
constexpr int most = 7;
template <class T, unsigned long N = all>
struct S {
    bool whole() const { return N == all; }
};
template <class T, int N = most>
struct R {
    int n() const { return N; }
};
template <int N = most + 1>
int twice() {
    return 2 * N;
}
int main() {
    S<int> s;
    S<int, 3> t;
    R<int> r;
    R<int, most> q;
    std::cout << s.whole() << t.whole() << r.n() << q.n() << twice() << twice<most>();
}
)cpp", "10771614"},
    {"AClassTemplateMadeFromAnArray", Standard::Cpp17, Feature::ClassTemplateDeduction, R"cpp(
#include <iostream>
template <class T, int N>
struct Few {
    T* at;
    int count;
    Few(T (&a)[N]) : at(a), count(N) {}
};
template <class T>
struct Any {
    const T* at;
    int count;
    template <int N>
    Any(const T (&a)[N]) : at(a), count(N) {}
};
template <class T, int N>
Any(const T (&)[N]) -> Any<T>;
int main() {
    int v[] = {4, 5};
    Few s(v);
    s.at[1] = 7;
    std::cout << v[1] << s.count;
    const double d[] = {1.5, 2.5, 3.5};
    Any a(d);
    std::cout << a.at[2] << a.count;
    Any t("hen");
    std::cout << t.at[0] << t.count;
}
)cpp", "723.53h4"},
    {"AConstexprFunctionCanReturnSomethingThatChanges", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
struct S {
    int* at;
    constexpr int& get() const { return *at; }
    constexpr int* place() const { return at; }
    constexpr const int& look() const { return *at; }
};
constexpr int& first(int* p) {
    return *p;
}
constexpr const int* second(const int* p) {
    return p + 1;
}
int main() {
    int n[] = {1, 2};
    S s{n};
    s.get() = 5;
    *s.place() += 1;
    first(n) += 1;
    std::cout << n[0] << s.look() << *second(n);
}
)cpp", "772"},
};

const Mistake kMistakes[] = {
    {"AnObjectDoesNotTakeAnExplicitConversion", Standard::Cpp11, R"cpp(
struct Box {
    int n;
    explicit Box(int x) : n(x) {}
};
int main() {
    Box b(1);
    b = 3;
}
)cpp", DiagCode::CannotConvert},
    {"ConstCastDoesNotChangeTheType", Standard::Cpp98, R"cpp(
int main() {
    const int x = 1;
    double* p = const_cast<double*>(&x);
}
)cpp", DiagCode::CannotConvert},
    {"ConstCastIsNotForValues", Standard::Cpp98, R"cpp(
int main() {
    const int x = 1;
    int y = const_cast<int>(x);
}
)cpp", DiagCode::CannotConvert},
    {"AMemberTemplateWithoutAnObject", Standard::Cpp98, R"cpp(
struct Cow {
    template <class T>
    void eat(T food) {}
};
int main() {
    Cow::eat(3);
}
)cpp", DiagCode::NoMatchingFunction},
    {"AnExplicitConstructorIsNotUsedForAnArgument", Standard::Cpp98, R"cpp(
struct Box {
    int n;
    explicit Box(int x) : n(x) {}
};
int take(Box b) {
    return b.n;
}
int main() {
    return take(3);
}
)cpp", DiagCode::ArgumentTypeMismatch},
    {"AnExplicitConstructorIsNotUsedForAValue", Standard::Cpp98, R"cpp(
struct Box {
    int n;
    explicit Box(int x) : n(x) {}
};
int main() {
    Box b = 3;
    return b.n;
}
)cpp", DiagCode::CannotConvert},
    {"AnExplicitConstructorIsNotUsedToReturn", Standard::Cpp98, R"cpp(
struct Box {
    int n;
    explicit Box(int x) : n(x) {}
};
Box make() {
    return 3;
}
int main() {
    return make().n;
}
)cpp", DiagCode::CannotConvert},
    {"APointerToVoidDropsConst", Standard::Cpp98, R"cpp(
int main() {
    const int x = 1;
    void* p = &x;
    return p == 0;
}
)cpp", DiagCode::CannotConvert},
    {"APointerToVoidDoesNotConvertBackByItself", Standard::Cpp98, R"cpp(
int main() {
    int x = 1;
    void* p = &x;
    int* q = p;
    return *q;
}
)cpp", DiagCode::CannotConvert},
    {"NothingCanBeReadThroughAPointerToVoid", Standard::Cpp98, R"cpp(
int main() {
    int x = 1;
    void* p = &x;
    return *p;
}
)cpp", DiagCode::InvalidOperands},
    {"APointerToVoidHasNoSteps", Standard::Cpp98, R"cpp(
int main() {
    int a[2] = {1, 2};
    void* p = a;
    return p + 1 == a;
}
)cpp", DiagCode::InvalidOperands},
    {"APointerToVoidHasNoElements", Standard::Cpp98, R"cpp(
int main() {
    int a[2] = {1, 2};
    void* p = a;
    return p[1];
}
)cpp", DiagCode::NotSubscriptable},
};

const Fault kFaults[] = {
    {"ADefaultObjectKeepsWhatHasNoValue", Standard::Cpp11, R"cpp(
struct P {
    int x;
    P() = default;
    P(int a) : x(a) {}
};
int main() {
    P p;
    return p.x;
}
)cpp", DiagCode::UninitializedRead},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Conversions, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Conversions, Mistakes, testing::ValuesIn(kMistakes), row_name);
INSTANTIATE_TEST_SUITE_P(Conversions, Faults, testing::ValuesIn(kFaults), row_name);
