/// @file SyntaxTest.cpp
/// @brief Tests of small parts of the language: initializers in if and switch, decltype, types after the parameters,
/// namespaces, enums, using, attributes, raw strings.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramTable.hpp"

using namespace cppi;
using cppi_test::completes;
using cppi_test::Mistake;
using cppi_test::Mistakes;
using cppi_test::row_name;
using cppi_test::Sample;
using cppi_test::Samples;
using cppi_test::standard;

namespace {

// clang-format off: each program is formatted on its own
const Sample kSamples[] = {
    {"IfInit", Standard::Cpp17, Feature::IfInitializers, R"cpp(
int f(int x) {
    return x * 2;
}
int main() {
    if (int n = f(3); n > 5)
        std::cout << n;
    else
        std::cout << -n;
    if (int n = f(2); n > 5)
        std::cout << n;
    else
        std::cout << -n;
    int k = 0;
    if (k = 7; k > 5) std::cout << k;
    if (; k > 5) std::cout << k;
    if (int a = 1, b = 2; int c = a + b) std::cout << a << b << c;
}
)cpp", "6-477123"},
    {"SwitchInit", Standard::Cpp17, Feature::IfInitializers, R"cpp(
enum class Color { Red, Green };
Color next() {
    return Color::Green;
}
int main() {
    switch (Color c = next(); c) {
        case Color::Red: std::cout << "r"; break;
        case Color::Green: std::cout << "g"; break;
    }
    switch (int n = 3; n + 1) {
        case 4: {
            std::cout << n;
            break;
        }
        default: std::cout << "?";
    }
}
)cpp", "g3"},
    {"InitInLoopsAndElse", Standard::Cpp17, Feature::IfInitializers, R"cpp(
int main() {
    for (int i = 0; i < 5; i++) {
        if (int r = i % 3; r == 0)
            continue;
        else if (int q = r * 10; q > 10)
            break;
        else
            std::cout << i << r << q << ' ';
    }
}
)cpp", "1110 "},
    {"InitDestroysTheObject", Standard::Cpp17, Feature::IfInitializers, R"cpp(
struct Lock {
    Lock() { std::cout << "("; }
    ~Lock() { std::cout << ")"; }
    bool ok() const { return true; }
};
int main() {
    if (Lock l; l.ok())
        std::cout << "in";
    else
        std::cout << "out";
    std::cout << "after";
}
)cpp", "(in)after"},
    {"RangeForInit", Standard::Cpp20, std::nullopt, R"cpp(
#include <vector>
std::vector<int> make() {
    return {1, 2, 3};
}
int main() {
    for (int i = 0; int x : make()) std::cout << i++ << x << ' ';
    for (auto v = make(); auto& x : v) {
        x *= 2;
        std::cout << x;
    }
}
)cpp", "01 12 23 246"},
    {"IfConstexprInit", Standard::Cpp17, Feature::IfConstexpr, R"cpp(
template <class T>
int size() {
    if constexpr (constexpr int n = sizeof(T); n > 4)
        return n;
    else
        return -n;
}
int main() {
    std::cout << size<double>() << size<int>();
}
)cpp", "8-4"},
    {"TrailingReturn", Standard::Cpp11, Feature::TrailingReturnTypes, R"cpp(
auto twice(int x) -> int {
    return 2 * x;
}
auto half(int x) -> double;
auto half(int x) -> double {
    return x / 2.0;
}
struct P {
    int x;
    auto get() const -> int { return x; }
    auto self() -> P& { return *this; }
    auto add(int n) -> P&;
    static auto make() -> P;
};
auto P::add(int n) -> P& {
    x += n;
    return *this;
}
auto P::make() -> P {
    P p;
    p.x = 3;
    return p;
}
int main() {
    P p = P::make();
    p.add(2).self().x++;
    std::cout << twice(4) << half(5) << p.get();
}
)cpp", "82.56"},
    {"TrailingTypeOfAClass", Standard::Cpp11, Feature::TrailingReturnTypes, R"cpp(
class List {
public:
    struct Node {
        int value;
    };
    auto first() -> Node*;

private:
    Node node;
};
auto List::first() -> Node* {
    node.value = 4;
    return &node;
}
int main() {
    List l;
    std::cout << l.first()->value;
}
)cpp", "4"},
    {"TrailingWithParameters", Standard::Cpp11, Feature::TrailingReturnTypes, R"cpp(
template <class A, class B>
auto add(A a, B b) -> decltype(a + b) {
    return a + b;
}
template <class T>
auto front(T& c) -> decltype(c[0]) {
    return c[0];
}
int main() {
    std::cout << add(1, 2.5) << add('a', 1) << ' ';
    int v[] = {1, 2, 3};
    front(v) = 9;
    std::cout << v[0];
}
)cpp", "3.598 9"},
    {"DecltypeOfAVariable", Standard::Cpp11, Feature::Decltype, R"cpp(
int main() {
    int x = 3;
    double d = 1.5;
    const int c = 4;
    decltype(x) y = 2.9;
    decltype(d) e = 2.5;
    decltype((x)) r = x;
    decltype(x + d) s = 1.25;
    r = 8;
    decltype(c) k = 5;
    decltype(&x) p = &x;
    *p += 1;
    std::cout << y << e << x << s << k;
}
)cpp", "22.591.255"},
    {"DecltypeOfAReference", Standard::Cpp11, Feature::Decltype, R"cpp(
int main() {
    int x = 1;
    int& r = x;
    decltype(r) s = x;
    s = 7;
    std::cout << x << r;
}
)cpp", "77"},
    {"DecltypeInTypes", Standard::Cpp11, Feature::Decltype, R"cpp(
#include <map>
#include <vector>
int main() {
    int x = 1;
    std::vector<decltype(x)> v;
    v.push_back(4);
    std::map<int, decltype(v)> m;
    m[1].push_back(6);
    decltype(v)::value_type z = 5;
    std::cout << v[0] << m[1][0] << z << sizeof(decltype(x));
}
)cpp", "4654"},
    {"DecltypeOfACallIsNotRun", Standard::Cpp11, Feature::Decltype, R"cpp(
int f() {
    std::cout << "run";
    return 1;
}
struct P {
    int x;
    double y;
};
int main() {
    decltype(f()) a = 2;
    P p = {1, 2.5};
    decltype(p.y) b = 1.5;
    decltype(P::x) c = 3;
    const P q = {3, 4};
    decltype((q.x)) d = q.x;
    std::cout << a << b << c << d;
}
)cpp", "21.533"},
    {"DecltypeAuto", Standard::Cpp14, std::nullopt, R"cpp(
int g = 5;
int& ref() {
    return g;
}
decltype(auto) same() {
    return ref();
}
decltype(auto) name() {
    return g;
}
decltype(auto) paren() {
    return (g);
}
auto copy() {
    return ref();
}
int main() {
    same() = 6;
    std::cout << g;
    paren() = 7;
    std::cout << g;
    decltype(auto) r = ref();
    r = 8;
    std::cout << g << name() << copy();
    decltype(auto) v = g;
    v = 1;
    std::cout << g;
}
)cpp", "678888"},
    {"AutoRvalueReference", Standard::Cpp11, Feature::Auto, R"cpp(
#include <vector>
int main() {
    int a = 1;
    auto&& r = a;
    r = 5;
    std::cout << a;
    auto&& t = a + 1;
    std::cout << t;
    std::vector<int> v = {1, 2, 3};
    for (auto&& x : v) x *= 2;
    for (auto&& x : v) std::cout << x;
    const int c = 4;
    auto&& k = c;
    std::cout << k;
}
)cpp", "562464"},
    {"Attributes", Standard::Cpp17, std::nullopt, R"cpp(
#include <cstdlib>
[[nodiscard]] int twice(int x) {
    return 2 * x;
}
[[deprecated]] void old() {}
struct [[nodiscard]] Result {
    int code;
};
Result run() {
    return Result{3};
}
void show([[maybe_unused]] int a, int b) {
    [[maybe_unused]] int c = a;
    std::cout << b;
}
[[noreturn]] void stop() {
    throw 1;
}
struct P {
    [[nodiscard]] int get() const { return 4; }
    [[maybe_unused]] int x = 0;
};
enum class [[nodiscard]] E { A };
int main() {
    int n = twice(2);
    switch (n) {
        case 4: n++; [[fallthrough]];
        case 5: n++; break;
        default: break;
    }
    if (n > 0) [[likely]] {
        std::cout << n;
    } else [[unlikely]] {
        std::cout << "no";
    }
    show(1, run().code);
    P p;
    std::cout << p.get();
    [[maybe_unused]] auto f = [] { return 1; };
    try {
        stop();
    } catch (int) {
        std::cout << "!";
    }
}
)cpp", "634!"},
    {"NestedNamespace", Standard::Cpp17, Feature::NestedNamespaces, R"cpp(
namespace farm::animals {
int cows = 3;
int count() {
    return cows;
}
namespace big {
int n = 7;
}
}  // namespace farm::animals
namespace farm {
int total() {
    return animals::count() + animals::big::n;
}
}  // namespace farm
int main() {
    std::cout << farm::animals::cows << farm::total();
}
)cpp", "310"},
    {"AnonymousNamespace", Standard::Cpp98, std::nullopt, R"cpp(
namespace {
int hidden = 4;
int twice(int x) {
    return 2 * x;
}
struct P {
    int x;
};
}  // namespace
namespace farm {
namespace {
int inner = 2;
}
int get() {
    return inner;
}
}  // namespace farm
int main() {
    P p = {1};
    std::cout << hidden << twice(3) << p.x << farm::get() << farm::inner << ::hidden;
}
)cpp", "461224"},
    {"NamespaceAlias", Standard::Cpp98, std::nullopt, R"cpp(
namespace farm {
namespace animals {
int cows = 3;
struct Cow {
    int id;
};
}  // namespace animals
}  // namespace farm
namespace fa = farm::animals;
int main() {
    namespace a = farm::animals;
    fa::Cow c = {5};
    std::cout << fa::cows << a::cows << c.id;
}
)cpp", "335"},
    {"InlineNamespace", Standard::Cpp11, std::nullopt, R"cpp(
namespace lib {
namespace v1 {
int f() {
    return 1;
}
}  // namespace v1
inline namespace v2 {
int f() {
    return 2;
}
struct P {
    int x;
};
}  // namespace v2
}  // namespace lib
int main() {
    lib::P p = {4};
    std::cout << lib::f() << lib::v1::f() << lib::v2::f() << p.x;
}
)cpp", "2124"},
    {"EnumBase", Standard::Cpp11, Feature::EnumClass, R"cpp(
enum Small : unsigned char { A, B = 200 };
enum class Big : long long { X = 5000000000LL };
enum class Later : short;
enum class Later : short { One = 1, Two };
int main() {
    Small s = B;
    Big b = Big::X;
    Later l = Later::Two;
    std::cout << sizeof(Small) << sizeof(b) << sizeof(Later) << int(s) << static_cast<long long>(b)
              << static_cast<int>(l);
}
)cpp", "18220050000000002"},
    {"ToUnderlying", Standard::Cpp23, std::nullopt, R"cpp(
#include <utility>
enum class C : unsigned char { A = 65 };
enum class D { A = 65 };
int main() {
    auto c = std::to_underlying(C::A);
    auto d = std::to_underlying(D::A);
    std::cout << c << d << sizeof(c) << sizeof(d);
}
)cpp", "A6514"},
    {"UsingEnum", Standard::Cpp20, Feature::UsingEnum, R"cpp(
enum class Color { Red, Green, Blue };
struct Traffic {
    enum class Light { Stop, Go };
    using enum Light;
};
const char* name(Color c) {
    switch (c) {
        using enum Color;
        case Red: return "red";
        case Green: return "green";
        case Blue: return "blue";
    }
    return "?";
}
int main() {
    {
        using Color::Blue;
        std::cout << name(Blue);
    }
    std::cout << name(Color::Red) << (Traffic::Go == Traffic::Light::Go);
    using enum Color;
    Color c = Green;
    std::cout << name(c);
}
)cpp", "bluered1green"},
    {"RawString", Standard::Cpp11, Feature::RawStrings, R"cpp(
#include <string>
int main() {
    const char* a = R"(say "hi" \t)";
    std::string b = R"x(a)" b)x";
    std::cout << a << b << R"(one
two)"
              << "-"
                 R"(\)"
                 "\n";
}
)cpp", "say \"hi\" \\ta)\" bone\ntwo-\\\n"},
    {"LambdaTemplate", Standard::Cpp20, Feature::TemplateLambdas, R"cpp(
#include <vector>
int main() {
    auto twice = []<class T>(T x) { return x + x; };
    auto size = []<typename T>(const std::vector<T>& v) {
        T sum = T();
        for (const T& x : v) sum += x;
        return sum;
    };
    auto both = []<class T>(T a, T b) -> T { return a < b ? b : a; };
    auto mix = []<class T>(T a, auto b) { return a + b; };
    std::vector<int> v = {1, 2, 3};
    std::cout << twice(4) << twice(1.5) << size(v) << both(3, 5) << mix(1, 0.5);
}
)cpp", "83651.5"},
    {"Constinit", Standard::Cpp20, Feature::Constinit, R"cpp(
constexpr int square(int x) {
    return x * x;
}
constinit int total = square(4);
struct P {
    int x;
    constexpr P(int n) : x(n) {}
};
constinit P p(3);
int next() {
    static constinit int n = 0;
    return ++n;
}
int main() {
    total++;
    p.x++;
    next();
    std::cout << total << p.x << next();
}
)cpp", "1742"},
    {"AliasInAFunction", Standard::Cpp98, std::nullopt, R"cpp(
namespace a {
namespace b {
int f(int x) {
    return x;
}
}  // namespace b
}  // namespace a
int main() {
    namespace n = a::b;
    using namespace n;
    std::cout << n::f(1) << f(2);
}
)cpp", "12"},
    {"UsingBaseMethod", Standard::Cpp98, std::nullopt, R"cpp(
struct Base {
    int f(int x) { return x; }
    int g() { return 9; }

protected:
    int hidden;
    int secret() { return 5; }
};
struct Derived : Base {
    using Base::f;
    int f(const char*) { return 100; }
    using Base::hidden;
    using Base::secret;
};
int main() {
    Derived d;
    d.hidden = 4;
    std::cout << d.f(3) << d.f("x") << d.hidden << d.secret() << d.g();
}
)cpp", "3100459"},
    {"InheritedConstructors", Standard::Cpp11, Feature::InheritedConstructors, R"cpp(
#include <string>
struct Animal {
    std::string name;
    int legs;
    Animal(std::string n, int l = 4) : name(n), legs(l) {}
    Animal(int l) : name("?"), legs(l) {}
    virtual ~Animal() {}
};
struct Cow : Animal {
    using Animal::Animal;
    int milk = 7;
};
int main() {
    Cow c("Lola");
    Cow d("Ana", 3);
    Cow e(2);
    std::cout << c.name << c.legs << c.milk << d.name << d.legs << e.name << e.legs;
}
)cpp", "Lola47Ana3?2"},
    {"InheritedConstructorsOfATemplate", Standard::Cpp11, Feature::InheritedConstructors, R"cpp(
#include <vector>
template <class T>
struct Stack : std::vector<T> {
    using std::vector<T>::vector;
    T top() const { return this->back(); }
};
int main() {
    Stack<int> s(3, 5);
    s.push_back(8);
    std::cout << s.size() << s.top() << s[0];
    Stack<int> t = {1, 2};
    std::cout << t.size();
}
)cpp", "4852"},
    {"OpaqueEnum", Standard::Cpp11, Feature::EnumClass, R"cpp(
enum class Level : short;
Level next(Level l);
enum class Level : short { Low = 1, High };
Level next(Level l) {
    return l == Level::Low ? Level::High : Level::Low;
}
int main() {
    std::cout << static_cast<int>(next(Level::Low)) << sizeof(Level) << '\n';
}
)cpp", "22\n"},
    {"UnscopedEnumBase", Standard::Cpp11, Feature::EnumClass, R"cpp(
enum Flag : unsigned char { Ready = 1, Loud = 200 };
int main() {
    Flag f = Loud;
    int n = f + Ready;
    std::cout << n << ' ' << sizeof(f) << ' ' << +f << '\n';
}
)cpp", "201 1 200\n"},
    {"LargeEnum", Standard::Cpp98, std::nullopt, R"cpp(
enum Big { Small = 1, Large = 4000000000 };
int main() {
    std::cout << Large << ' ' << (Large > Small) << '\n';
}
)cpp", "4000000000 1\n"},
    {"BoolEnum", Standard::Cpp11, Feature::EnumClass, R"cpp(
enum class Door : bool { Closed, Open };
int main() {
    Door d = static_cast<Door>(5);
    std::cout << (d == Door::Open) << sizeof(d) << '\n';
}
)cpp", "11\n"},
    {"UsingEnumInAClass", Standard::Cpp20, Feature::UsingEnum, R"cpp(
enum class Color { Red, Green };
struct Lamp {
    using enum Color;
    Color now = Green;
    bool is_red() const { return now == Red; }
};
int main() {
    Lamp l;
    std::cout << l.is_red() << (l.now == Lamp::Green) << '\n';
}
)cpp", "01\n"},
    {"UsingOneEnumerator", Standard::Cpp20, Feature::UsingEnum, R"cpp(
enum class Color { Red, Green };
int main() {
    using Color::Green;
    Color c = Green;
    std::cout << (c == Color::Green) << '\n';
}
)cpp", "1\n"},
    {"UsingEnumWithTheNamespace", Standard::Cpp20, Feature::UsingEnum, R"cpp(
namespace farm {
enum class Crop { Corn, Wheat };
}
int main() {
    using enum farm::Crop;
    std::cout << static_cast<int>(Wheat) << '\n';
}
)cpp", "1\n"},
    {"UsingBaseWithOwnOverload", Standard::Cpp98, std::nullopt, R"cpp(
struct Animal {
    void eat(int n) { std::cout << "int" << n; }
    void eat(double d) { std::cout << "double" << d; }
};
struct Cow : Animal {
    using Animal::eat;
    void eat(const char* s) { std::cout << s; }
    void eat(int n) { std::cout << "cow" << n; }
};
int main() {
    Cow c;
    c.eat("hay ");
    c.eat(2);
    std::cout << ' ';
    c.eat(2.5);
    std::cout << '\n';
}
)cpp", "hay cow2 double2.5\n"},
    {"UsingMakesPublic", Standard::Cpp98, std::nullopt, R"cpp(
class Tool {
protected:
    int uses;
    int count() const { return uses; }

public:
    Tool() : uses(4) {}
};
struct Axe : Tool {
    using Tool::count;
    using Tool::uses;
};
int main() {
    Axe a;
    a.uses = 7;
    std::cout << a.count() << '\n';
}
)cpp", "7\n"},
    {"InheritedConstructorsWithMembers", Standard::Cpp11, Feature::InheritedConstructors, R"cpp(
#include <string>
struct Animal {
    std::string name;
    int age;
    Animal(std::string n, int a = 1) : name(n), age(a) {}
    explicit Animal(int a) : name("?"), age(a) {}
};
struct Cow : Animal {
    using Animal::Animal;
    int milk = 5;
};
int main() {
    Cow a("Lola", 3);
    Cow b("Rosa");
    Cow c(8);
    std::cout << a.name << a.age << a.milk << b.name << b.age << c.name << c.age << '\n';
}
)cpp", "Lola35Rosa1?8\n"},
    {"OwnConstructorWithInheritedOnes", Standard::Cpp11, Feature::InheritedConstructors, R"cpp(
struct A {
    int x;
    A() : x(0) {}
    A(int a) : x(a) {}
};
struct B : A {
    using A::A;
    B(const char*) : A(9) {}
};
int main() {
    B a(3);
    B b("x");
    std::cout << a.x << b.x << '\n';
}
)cpp", "39\n"},
    {"DefaultOneStillThere", Standard::Cpp11, Feature::InheritedConstructors, R"cpp(
struct A {
    int x;
    A() : x(1) {}
    A(int a) : x(a) {}
};
struct B : A {
    using A::A;
};
int main() {
    B a;
    B b(5);
    B c = b;
    std::cout << a.x << b.x << c.x << '\n';
}
)cpp", "155\n"},
    {"AutoReferenceReturned", Standard::Cpp14, std::nullopt, R"cpp(
int field[3] = {1, 2, 3};
auto& at(int i) {
    return field[i];
}
auto* first() {
    return field;
}
const auto& seen() {
    return field[2];
}
decltype(auto) again(int i) {
    return (field[i]);
}
decltype(auto) copied(int i) {
    int v = field[i];
    return v;
}
int main() {
    at(0) = 9;
    again(1) = 8;
    std::cout << field[0] << field[1] << *first() << seen() << copied(1) << '\n';
}
)cpp", "98938\n"},
    {"TrailingInATemplate", Standard::Cpp11, Feature::TrailingReturnTypes, R"cpp(
#include <vector>
template <class A, class B>
auto add(A a, B b) -> decltype(a + b) {
    return a + b;
}
template <class C>
auto size_of(const C& c) -> decltype(c.size()) {
    return c.size();
}
int size_of(int) {
    return -1;
}
int main() {
    std::vector<int> v(4);
    std::cout << add(1, 2.5) << ' ' << size_of(v) << size_of(7) << '\n';
}
)cpp", "3.5 4-1\n"},
    {"TrailingThatNamesAMember", Standard::Cpp11, Feature::TrailingReturnTypes, R"cpp(
struct Box {
    int value;
    auto get() const -> decltype(value) { return value; }
    auto me() -> Box& { return *this; }
};
int main() {
    Box b{4};
    b.me().value = 6;
    std::cout << b.get() << '\n';
}
)cpp", "6\n"},
    {"Declval", Standard::Cpp11, Feature::Decltype, R"cpp(
#include <utility>
struct Cow {
    double milk(int) { return 1.5; }
    Cow(int) {}
};
int main() {
    decltype(std::declval<Cow>().milk(1)) a = 2.5;
    std::cout << a << '\n';
}
)cpp", "2.5\n"},
    {"AutoRvalueInALoop", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <vector>
int main() {
    std::vector<int> v = {1, 2, 3};
    for (auto&& x : v) {
        x *= 2;
    }
    std::cout << v[0] << v[2];
    auto&& t = 5;
    t++;
    std::cout << t << '\n';
}
)cpp", "266\n"},
    {"NestedNamespaceReopened", Standard::Cpp17, Feature::NestedNamespaces, R"cpp(
namespace farm::animals {
int cows = 2;
}
namespace farm {
int total() {
    return animals::cows + 1;
}
}  // namespace farm
namespace farm::animals {
int all() {
    return cows + total();
}
}  // namespace farm::animals
int main() {
    namespace fa = farm::animals;
    std::cout << fa::all() << '\n';
}
)cpp", "5\n"},
    {"InlineNamespaceWithATemplate", Standard::Cpp11, std::nullopt, R"cpp(
namespace lib {
inline namespace v2 {
template <class T>
T twice(T a) {
    return a * 2;
}
struct Box {
    int n = 3;
};
}  // namespace v2
namespace v1 {
int twice(int a) {
    return -a;
}
}  // namespace v1
}  // namespace lib
int main() {
    lib::Box b;
    std::cout << lib::twice(b.n) << lib::v1::twice(1) << lib::v2::twice(4) << '\n';
}
)cpp", "6-18\n"},
    {"IfConstexprWithInitInATemplate", Standard::Cpp17, Feature::IfConstexpr, R"cpp(
#include <string>
template <class T>
std::string kind(T a) {
    if constexpr (const int size = sizeof(a); size == 8) {
        return "big";
    } else {
        return "small";
    }
}
int main() {
    std::cout << kind(1.5) << kind('a') << '\n';
}
)cpp", "bigsmall\n"},
    {"RawStringWithADelimiter", Standard::Cpp11, Feature::RawStrings, R"cpp(
int main() {
    std::cout << R"x(a "(quoted)" b)x" << '\n'
              << R"(one
two)" << '\n';
}
)cpp", "a \"(quoted)\" b\none\ntwo\n"},
    {"LambdaTemplateWithAuto", Standard::Cpp20, Feature::TemplateLambdas, R"cpp(
#include <vector>
int main() {
    auto count = []<class T>(const std::vector<T>& v, auto extra) {
        T sum{};
        for (const T& x : v) {
            sum += x;
        }
        return sum + extra;
    };
    auto convert = []<typename T, typename U = int>(T a) -> U { return static_cast<U>(a); };
    std::cout << count(std::vector<int>{1, 2}, 0.5) << convert(7.9) << '\n';
}
)cpp", "3.57\n"},
    {"ConstinitCounter", Standard::Cpp20, Feature::Constinit, R"cpp(
constexpr int start() {
    return 4;
}
constinit int next = start();
int take() {
    static constinit int calls = 10;
    return ++calls + next++;
}
int main() {
    take();
    std::cout << take() << next << '\n';
}
)cpp", "176\n"},
    {"SizeofAMember", Standard::Cpp11, std::nullopt, R"cpp(
struct P {
    char a;
    double b;
};
int main() {
    std::cout << sizeof(P::b) << sizeof(P::a) << '\n';
}
)cpp", "81\n"},
    {"AttributesOfEnums", Standard::Cpp17, std::nullopt, R"cpp(
enum class [[nodiscard]] Crop { Corn, Wheat [[deprecated("rye")]] = 4, Rye };
int main() {
    std::cout << static_cast<int>(Crop::Rye) << '\n';
}
)cpp", "5\n"},
    {"EnumWithATypeGoesToThatTypeFirst", Standard::Cpp11, Feature::EnumClass, R"cpp(
enum Flag : unsigned char { Loud = 200 };
enum Plain { One = 1 };
void show(int) {
    std::cout << "int ";
}
void show(unsigned char) {
    std::cout << "uchar ";
}
int main() {
    show(Loud);
    show(One);
    std::cout << '\n';
}
)cpp", "uchar int \n"},
    {"AliasInTheSignatureOfSeveral", Standard::Cpp11, Feature::TrailingReturnTypes, R"cpp(
#include <vector>
template <class C>
auto total(const C& c) -> decltype(c.size() + 0) {
    int s = 0;
    for (int x : c) {
        s += x;
    }
    return s;
}
template <class T>
auto total(T a) -> decltype(a * 1) {
    return a;
}
int main() {
    std::vector<int> v = {1, 2};
    std::cout << total(v) << total(5) << '\n';
}
)cpp", "35\n"},
    {"MembersWhoseSignatureFails", Standard::Cpp11, Feature::TrailingReturnTypes, R"cpp(
#include <vector>
struct Printer {
    template <class C>
    auto show(const C& c) -> decltype(c.size()) {
        std::cout << "many ";
        return c.size();
    }
    template <class T>
    auto show(T a) -> decltype(a * 1) {
        std::cout << "one ";
        return a;
    }
};
struct Any {
    int kind;
    template <class C, class N = decltype(std::declval<C>().size())>
    Any(const C&, int) : kind(1) {}
    template <class T>
    Any(T, long) : kind(2) {}
};
int main() {
    Printer p;
    std::vector<int> v(3);
    std::cout << p.show(v) << p.show(5) << Any(v, 1).kind << Any(7, 1).kind << '\n';
}
)cpp", "many 3one 512\n"},
    {"AliasTemplate", Standard::Cpp11, Feature::TypeAliases, R"cpp(
#include <vector>
template <class T>
using Grid = std::vector<std::vector<T>>;
int main() {
    Grid<int> field(2, std::vector<int>(3, 7));
    std::cout << field.size() << field[1].size() << field[1][2] << '\n';
}
)cpp", "237\n"},
    {"AliasDeduced", Standard::Cpp11, Feature::TypeAliases, R"cpp(
#include <vector>
template <class T>
using Row = std::vector<T>;
template <class T>
T first(const Row<T>& row) {
    return row[0];
}
int main() {
    std::vector<int> v = {4, 5};
    std::cout << first(v) << '\n';
}
)cpp", "4\n"},
    {"AliasWithOneFixed", Standard::Cpp11, Feature::TypeAliases, R"cpp(
#include <map>
#include <string>
template <class V>
using ByName = std::map<std::string, V>;
int main() {
    ByName<int> seeds;
    seeds["corn"] = 3;
    std::cout << seeds["corn"] << '\n';
}
)cpp", "3\n"},
    {"AliasOfAPointer", Standard::Cpp11, Feature::TypeAliases, R"cpp(
template <class T>
using Pointer = T*;
int main() {
    int a = 3;
    Pointer<int> p = &a;
    *p = 8;
    std::cout << a << '\n';
}
)cpp", "8\n"},
    {"AliasInAClass", Standard::Cpp11, Feature::TypeAliases, R"cpp(
#include <vector>
struct Farm {
    template <class T>
    using Row = std::vector<T>;
    Row<int> plants{1, 2, 3};
};
int main() {
    Farm f;
    Farm::Row<double> d{1.5};
    std::cout << f.plants.size() << ' ' << d[0] << '\n';
}
)cpp", "3 1.5\n"},
    {"AliasWithDefault", Standard::Cpp11, Feature::TypeAliases, R"cpp(
#include <array>
template <class T, int N = 4>
using Box = std::array<T, N>;
int main() {
    Box<int> b{};
    Box<int, 2> c{};
    std::cout << b.size() << c.size() << '\n';
}
)cpp", "42\n"},
};

const Mistake kMistakes[] = {
    {"AliasOfAnUnknownNamespace", Standard::Cpp11, R"cpp(
namespace farm = nothing;
int main() {}
)cpp", DiagCode::UnknownIdentifier},
    {"UsingEnumOfAnUnknownType", Standard::Cpp20, R"cpp(
int main() {
    using enum Nothing;
}
)cpp", DiagCode::UnknownType},
    {"UsingEnumOfAClass", Standard::Cpp20, R"cpp(
struct P {};
int main() {
    using enum P;
}
)cpp", DiagCode::UnknownType},
    {"AnEnumeratorThatDoesNotExist", Standard::Cpp20, R"cpp(
enum class Color { Red };
int main() {
    using Color::Blue;
}
)cpp", DiagCode::NoMember},
    {"TwoEnumsWithTheSameNameInside", Standard::Cpp20, R"cpp(
enum class Color { Red };
enum class Light { Red };
int main() {
    using enum Color;
    using enum Light;
}
)cpp", DiagCode::Redefinition},
    {"EnumOfDoubles", Standard::Cpp11, R"cpp(
enum class E : double { A };
int main() {}
)cpp", DiagCode::CannotConvert},
    {"AValueThatDoesNotFit", Standard::Cpp11, R"cpp(
enum class E : unsigned char { A = 300 };
int main() {}
)cpp", DiagCode::IntegerOutOfRange},
    {"TheNextValueDoesNotFit", Standard::Cpp11, R"cpp(
enum class E : unsigned char { A = 255, B };
int main() {}
)cpp", DiagCode::IntegerOutOfRange},
    {"AnEnumDefinedTwice", Standard::Cpp11, R"cpp(
enum class E { A };
enum class E { B };
int main() {}
)cpp", DiagCode::Redefinition},
    {"ConstinitWithACall", Standard::Cpp20, R"cpp(
int f() {
    return 3;
}
constinit int x = f();
int main() {}
)cpp", DiagCode::NotConstant},
    {"ConstexprWithACall", Standard::Cpp11, R"cpp(
int f() {
    return 3;
}
int main() {
    constexpr int x = f();
}
)cpp", DiagCode::NotConstant},
    {"ConstexprWithAVariable", Standard::Cpp11, R"cpp(
int main() {
    int a = 2;
    constexpr int x = a + 1;
}
)cpp", DiagCode::NotConstant},
    {"ConstexprWithACallForAVariable", Standard::Cpp11, R"cpp(
constexpr int twice(int n) {
    return 2 * n;
}
int main() {
    int a = 2;
    constexpr int x = twice(a) + 1;
}
)cpp", DiagCode::NotConstant},
    {"ConstinitWithACallForAVariable", Standard::Cpp20, R"cpp(
constexpr int twice(int n) {
    return 2 * n;
}
int a = 2;
constinit int x = twice(twice(a));
int main() {}
)cpp", DiagCode::NotConstant},
    {"ConstexprThatDependsOnAVariable", Standard::Cpp11, R"cpp(
int main() {
    bool open = true;
    constexpr int x = open ? 1 : 2;
}
)cpp", DiagCode::NotConstant},
    {"ConstexprWithAConditionOfAVariable", Standard::Cpp11, R"cpp(
int main() {
    bool open = true;
    constexpr bool x = open && true;
}
)cpp", DiagCode::NotConstant},
    {"UsingAMemberThatDoesNotExist", Standard::Cpp98, R"cpp(
struct A {
    void f() {}
};
struct B : A {
    using A::g;
};
int main() {}
)cpp", DiagCode::NoMember},
    {"UsingAMemberOfAClassThatIsNotABase", Standard::Cpp98, R"cpp(
struct A {
    void f() {}
};
struct B {
    using A::f;
};
int main() {}
)cpp", DiagCode::DeclarationNotAllowed},
    {"InheritedConstructorsWithOtherArguments", Standard::Cpp11, R"cpp(
struct A {
    A(int) {}
};
struct B : A {
    using A::A;
};
int main() {
    B b(1, 2);
}
)cpp", DiagCode::ArgumentCountMismatch},
    {"InheritedConstructorsAreNotTheDefaultOne", Standard::Cpp11, R"cpp(
struct A {
    A(int) {}
};
struct B : A {
    using A::A;
};
int main() {
    B b;
}
)cpp", DiagCode::NoDefaultConstructor},
    {"APrivateConstructorStaysPrivate", Standard::Cpp11, R"cpp(
class A {
    A(int) {}
};
struct B : A {
    using A::A;
};
int main() {
    B b(1);
}
)cpp", DiagCode::InaccessibleMember},
    {"DecltypeOfAnUnknownName", Standard::Cpp11, R"cpp(
int main() {
    decltype(nothing) a = 1;
}
)cpp", DiagCode::UnknownIdentifier},
    {"ReturnTypeOfAnUnknownName", Standard::Cpp11, R"cpp(
auto f(int a) -> decltype(a + b) {
    return a;
}
int main() {}
)cpp", DiagCode::UnknownIdentifier},
    {"DecltypeKeepsConst", Standard::Cpp11, R"cpp(
int main() {
    const int a = 1;
    decltype(a) b = 2;
    b = 3;
}
)cpp", DiagCode::NotAssignable},
    {"DecltypeOfAReferenceNeedsSomething", Standard::Cpp11, R"cpp(
int main() {
    int a = 1;
    decltype((a)) b;
}
)cpp", DiagCode::UninitializedConst},
    {"TheVariableOfAnIfEndsWithIt", Standard::Cpp17, R"cpp(
int main() {
    if (int a = 1; a > 0) {
    }
    return a;
}
)cpp", DiagCode::UnknownIdentifier},
    {"TheVariableOfASwitchEndsWithIt", Standard::Cpp17, R"cpp(
int main() {
    switch (int a = 1; a) {
        default: break;
    }
    return a;
}
)cpp", DiagCode::UnknownIdentifier},
    {"LambdaWithOneTypeForTwoArguments", Standard::Cpp20, R"cpp(
int main() {
    auto f = []<class T>(T a, T b) { return a + b; };
    f(1, 2.5);
}
)cpp", DiagCode::NoMatchingFunction},
    {"AMemberMadePrivate", Standard::Cpp98, R"cpp(
struct A {
    void f() {}
};
class B : public A {
    using A::f;
};
int main() {
    B b;
    b.f();
}
)cpp", DiagCode::InaccessibleMember},
    {"ADataMemberMadePrivate", Standard::Cpp98, R"cpp(
struct A {
    int x;
};
class B : public A {
    using A::x;
};
int main() {
    B b;
    b.x = 3;
}
)cpp", DiagCode::InaccessibleMember},
    {"AScopedEnumIsNotANumber", Standard::Cpp11, R"cpp(
enum class E : unsigned char { A = 3 };
int main() {
    int a = E::A;
}
)cpp", DiagCode::CannotConvert},
    {"EnumeratorsStayInside", Standard::Cpp11, R"cpp(
enum class E : int { A };
int main() {
    E e = A;
}
)cpp", DiagCode::UnknownIdentifier},
    {"AutoByReferenceToATemporary", Standard::Cpp14, R"cpp(
int f() {
    return 1;
}
auto& g() {
    return f();
}
int main() {
    g();
}
)cpp", DiagCode::ReferenceNeedsLvalue},
    {"TwoTypesForAutoReturn", Standard::Cpp14, R"cpp(
auto f(bool a) {
    if (a) {
        return 1;
    }
    return 2.5;
}
int main() {
    f(true);
}
)cpp", DiagCode::ReturnTypeMismatch},
    {"ANameOfANestedNamespaceOutside", Standard::Cpp17, R"cpp(
namespace farm::animals {
int cows = 3;
}
int main() {
    return farm::cows;
}
)cpp", DiagCode::UnknownIdentifier},
    {"AnAliasTemplateWithoutArguments", Standard::Cpp11, R"cpp(
#include <vector>
template <class T>
using Row = std::vector<T>;
int main() {
    Row r;
}
)cpp", DiagCode::UnknownType},
    {"AnAliasTemplateWithTooManyArguments", Standard::Cpp11, R"cpp(
#include <vector>
template <class T>
using Row = std::vector<T>;
int main() {
    Row<int, int, int> r;
}
)cpp", DiagCode::TemplateDeduction},
    {"AnAliasTemplateTwice", Standard::Cpp11, R"cpp(
template <class T>
using A = T;
template <class T>
using A = T*;
int main() {}
)cpp", DiagCode::Redefinition},
    {"ALambdaWithTwoTypesOfResult", Standard::Cpp11, R"cpp(
int main() {
    auto f = [](bool a) {
        if (a) {
            return 1;
        }
        return 2.5;
    };
    f(true);
}
)cpp", DiagCode::ReturnTypeMismatch},
    {"UnscopedEnumSaysNoTypeAndHasNoBody", Standard::Cpp11, R"cpp(
enum Color;
int main() {}
)cpp", DiagCode::UnknownType},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Syntax, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Syntax, Mistakes, testing::ValuesIn(kMistakes), row_name);

// --- Escapes -----------------------------------------------------------------

TEST(Escapes, OneThatDoesNotExistIsAWarningAndLosesItsBackslash) {
    const auto r = completes(R"(std::cout << "a\_b" << '\d';)");
    EXPECT_EQ(r.result.output, "a_bd");
    const auto& found = r.compiled.diagnostics;
    CPPI_REQUIRE(found.size() == 2U);
    EXPECT_EQ(found[0].code, DiagCode::UnknownEscape);
    EXPECT_EQ(found[0].severity, Severity::Warning);
    CPPI_REQUIRE(found[0].args.size() == 1U);
    EXPECT_EQ(std::get<std::string>(found[0].args[0].value), "\\_");
    EXPECT_EQ(found[0].range.begin.column, 16U);  // the escape, not the whole text
    EXPECT_EQ(found[0].range.end.column, 18U);
    EXPECT_EQ(std::get<std::string>(found[1].args[0].value), "\\d");
}

TEST(Escapes, TheWarningIsGivenOnceForEachPlace) {
    const auto inside = completes("#define HILL \"_/\\_\"\nstd::cout << HILL << HILL;");
    EXPECT_EQ(inside.result.output, "_/__/_");
    CPPI_REQUIRE(!inside.compiled.diagnostics.empty());
    EXPECT_EQ(inside.compiled.diagnostics[0].code, DiagCode::UnknownEscape);

    const auto in_template = completes(R"(
        template <class T> void draw(T) { std::cout << "\_"; }
        int main() { draw(1); draw('a'); })");
    EXPECT_EQ(in_template.compiled.diagnostics.size(), 1U);
}

TEST(Escapes, ACharacterCanBeWrittenWithItsNumber) {
    const auto r = completes(R"(std::cout << "caf\u00e9 \U0001F33E \x41\102\?";)");
    EXPECT_EQ(r.result.output, "caf\xC3\xA9 \xF0\x9F\x8C\xBE AB?");
    EXPECT_TRUE(r.compiled.diagnostics.empty());
}

TEST(Escapes, ARawTextHasNone) {
    const auto r = completes(R"cpp(std::cout << R"(_/\_)";)cpp", standard(Standard::Cpp11));
    EXPECT_EQ(r.result.output, "_/\\_");
    EXPECT_TRUE(r.compiled.diagnostics.empty());
}
