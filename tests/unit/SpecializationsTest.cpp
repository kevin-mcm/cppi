/// @file SpecializationsTest.cpp
/// @brief Tests of specializations, variable templates and the arguments of every kind that a template takes.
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
    {"SpecializationOfAClass", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
struct Name {
    static const char* of() { return "thing"; }
};
template <>
struct Name<int> {
    static const char* of() { return "int"; }
};
template <>
struct Name<double> {
    static const char* of() { return "double"; }
};
int main() {
    std::cout << Name<char>::of() << ' ' << Name<int>::of() << ' ' << Name<double>::of() << '\n';
}
)cpp", "thing int double\n"},
    {"SpecializationOfAClassWithOtherMembers", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
class Box {
public:
    Box(T v) : value_(v) {}
    T get() const { return value_; }

private:
    T value_;
};
template <>
class Box<bool> {
public:
    Box(bool v) : bits_(v ? 1 : 0) {}
    const char* get() const { return bits_ == 1 ? "yes" : "no"; }
    int bits() const { return bits_; }

private:
    int bits_;
};
int main() {
    Box<int> a(5);
    Box<bool> b(true);
    std::cout << a.get() << b.get() << b.bits() << '\n';
}
)cpp", "5yes1\n"},
    {"PartialSpecializationForPointers", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
struct Show {
    static void it(T x) { std::cout << x << ' '; }
};
template <class T>
struct Show<T*> {
    static void it(T* x) { std::cout << '*' << *x << ' '; }
};
int main() {
    int a = 3;
    int* p = &a;
    Show<int>::it(a);
    Show<int*>::it(p);
    std::cout << '\n';
}
)cpp", "3 *3 \n"},
    {"PartialSpecializationByOneArgument", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class A, class B>
struct Pair {
    static int kind() { return 0; }
};
template <class A>
struct Pair<A, int> {
    static int kind() { return 1; }
};
template <class T>
struct Pair<T, T> {
    static int kind() { return 2; }
};
template <>
struct Pair<int, int> {
    static int kind() { return 3; }
};
int main() {
    std::cout << Pair<char, char>::kind() << Pair<char, int>::kind() << Pair<int, int>::kind()
              << Pair<int, char>::kind() << '\n';
}
)cpp", "2130\n"},
    {"FactorialAtCompileTime", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <int N>
struct Fact {
    static const int value = N * Fact<N - 1>::value;
};
template <>
struct Fact<0> {
    static const int value = 1;
};
int main() {
    int a[Fact<3>::value];
    std::cout << Fact<5>::value << ' ' << sizeof(a) / sizeof(a[0]) << '\n';
}
)cpp", "120 6\n"},
    {"FactorialWithAnEnum", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <int N>
struct Fib {
    enum { value = Fib<N - 1>::value + Fib<N - 2>::value };
};
template <>
struct Fib<1> {
    enum { value = 1 };
};
template <>
struct Fib<0> {
    enum { value = 0 };
};
int main() {
    std::cout << Fib<10>::value << '\n';
}
)cpp", "55\n"},
    {"SpecializationOfAFunction", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
bool same(T a, T b) {
    return a == b;
}
template <>
bool same<double>(double a, double b) {
    double d = a - b;
    return d < 0.01 && d > -0.01;
}
int main() {
    std::cout << same(1, 1) << same(1.0, 1.001) << same<double>(1, 2) << '\n';
}
)cpp", "110\n"},
    {"SpecializationOfAFunctionWithoutArguments", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
const char* name(T) {
    return "other";
}
template <>
const char* name(int) {
    return "int";
}
template <>
const char* name(char*) {
    return "text";
}
template <class T>
T zero() {
    return T();
}
template <>
int zero<int>() {
    return -1;
}
int main() {
    char c[] = "a";
    std::cout << name(2.5) << name(2) << name(c) << zero<int>() << zero<double>() << '\n';
}
)cpp", "otherinttext-10\n"},
    {"SpecializationOfAContainer", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
#include <vector>
template <class T>
struct Count {
    static int of(const T&) { return 1; }
};
template <class T>
struct Count<std::vector<T>> {
    static int of(const std::vector<T>& v) {
        int n = 0;
        for (int i = 0; i < (int)v.size(); i++) {
            n += Count<T>::of(v[i]);
        }
        return n;
    }
};
int main() {
    std::vector<std::vector<int>> v(2, std::vector<int>(3));
    std::cout << Count<int>::of(4) << Count<std::vector<std::vector<int>>>::of(v) << '\n';
}
)cpp", "16\n"},
    {"SpecializationForArrays", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
struct Size {
    static int of() { return 0; }
};
template <class T, int N>
struct Size<T[N]> {
    static int of() { return N; }
};
template <class T>
struct Size<T[]> {
    static int of() { return -1; }
};
int main() {
    std::cout << Size<int>::of() << Size<int[4]>::of() << Size<char[]>::of() << '\n';
}
)cpp", "04-1\n"},
    {"SpecializationForFunctions", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
struct Args {
    static int count() { return -1; }
};
template <class R>
struct Args<R()> {
    static int count() { return 0; }
};
template <class R, class A>
struct Args<R(A)> {
    static int count() { return 1; }
};
template <class R, class A, class B>
struct Args<R (*)(A, B)> {
    static int count() { return 2; }
};
int main() {
    std::cout << Args<int>::count() << Args<int()>::count() << Args<void(int)>::count()
              << Args<int (*)(int, char)>::count() << '\n';
}
)cpp", "-1012\n"},
    {"SpecializationForConstAndReferences", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
struct Bare {
    typedef T type;
    static int kind() { return 0; }
};
template <class T>
struct Bare<const T> {
    typedef T type;
    static int kind() { return 1; }
};
template <class T>
struct Bare<T&> {
    typedef T type;
    static int kind() { return 2; }
};
template <class T>
struct Bare<const T&> {
    typedef T type;
    static int kind() { return 3; }
};
int main() {
    Bare<const int>::type a = 1;
    a = 2;
    Bare<const int&>::type b = a;
    b++;
    std::cout << Bare<int>::kind() << Bare<const int>::kind() << Bare<int&>::kind() << Bare<const int&>::kind() << a
              << b << '\n';
}
)cpp", "012323\n"},
    {"MembersOfASpecializationDefinedOutside", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
class Bag {
public:
    void add(T);
    int size() const;

private:
    int n_;
};
template <>
class Bag<bool> {
public:
    Bag();
    void add(bool b);
    int size() const { return yes_; }

private:
    int yes_;
};
Bag<bool>::Bag() : yes_(0) {}
void Bag<bool>::add(bool b) {
    if (b) {
        yes_++;
    }
}
int main() {
    Bag<bool> b;
    b.add(true);
    b.add(false);
    b.add(true);
    std::cout << b.size() << '\n';
}
)cpp", "2\n"},
    {"MembersOfAPartialSpecializationDefinedOutside", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
struct Ref {
    T get();
    T v;
};
template <class T>
struct Ref<T*> {
    T get();
    T* v;
};
template <class T>
T Ref<T>::get() {
    return v;
}
template <class T>
T Ref<T*>::get() {
    return *v * 2;
}
int main() {
    int n = 4;
    Ref<int> a = {n};
    Ref<int*> b = {&n};
    std::cout << a.get() << b.get() << '\n';
}
)cpp", "48\n"},
    {"SpecializationOfAMemberFunction", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
struct Printer {
    void show(T x) { std::cout << x << ' '; }
    void twice(T x) {
        show(x);
        show(x);
    }
};
template <>
void Printer<bool>::show(bool b) {
    std::cout << (b ? "yes " : "no ");
}
int main() {
    Printer<int> a;
    Printer<bool> b;
    a.twice(3);
    b.twice(true);
    std::cout << '\n';
}
)cpp", "3 3 yes yes \n"},
    {"ASpecializationThatUsesTheGeneralOne", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
template <class T>
struct Less {
    bool operator()(const T& a, const T& b) const { return a < b; }
};
template <class T>
struct Less<T*> {
    bool operator()(T* a, T* b) const { return Less<T>()(*a, *b); }
};
int main() {
    int a = 2;
    int b = 3;
    int* p = &a;
    int* q = &b;
    std::cout << Less<int>()(3, 2) << Less<int*>()(p, q) << '\n';
}
)cpp", "01\n"},
    {"ListOfTypes", Standard::Cpp98, Feature::TemplateSpecialization, R"cpp(
struct End {};
template <class H, class T>
struct List {};
template <class L>
struct Length;
template <>
struct Length<End> {
    enum { value = 0 };
};
template <class H, class T>
struct Length<List<H, T>> {
    enum { value = 1 + Length<T>::value };
};
int main() {
    std::cout << Length<List<int, List<char, List<bool, End>>>>::value << '\n';
}
)cpp", "3\n"},
    {"SpecializationInANamespace", Standard::Cpp17, Feature::TemplateSpecialization, R"cpp(
#include <string>
namespace farm {
template <class T>
struct Price {
    static int of() { return 1; }
};
struct Cow {};
}  // namespace farm
namespace farm {
template <>
struct Price<Cow> {
    static int of() { return 50; }
};
}  // namespace farm
template <>
struct farm::Price<int> {
    static int of() { return 7; }
};
int main() {
    std::cout << farm::Price<char>::of() << farm::Price<farm::Cow>::of() << farm::Price<int>::of() << '\n';
}
)cpp", "1507\n"},
    {"SpecializationOfHashAndLess", Standard::Cpp11, Feature::TemplateSpecialization, R"cpp(
#include <functional>
struct Point {
    int x;
    int y;
};
namespace std {
template <>
struct less<Point> {
    bool operator()(const Point& a, const Point& b) const { return a.x < b.x; }
};
}  // namespace std
int main() {
    Point a = {1, 5};
    Point b = {2, 1};
    std::less<Point> l;
    std::cout << l(a, b) << l(b, a) << std::less<int>()(1, 2) << '\n';
}
)cpp", "101\n"},
    {"OverloadsFromTheGeneralToTheSpecial", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
int kind(T) {
    return 1;
}
template <class T>
int kind(T*) {
    return 2;
}
template <class T>
int kind(const T*) {
    return 3;
}
int main() {
    int a = 1;
    const int b = 2;
    std::cout << kind(a) << kind(&a) << kind(&b) << '\n';
}
)cpp", "123\n"},
    {"OverloadsForAContainer", Standard::Cpp98, std::nullopt, R"cpp(
#include <vector>
template <class T>
int depth(const T&) {
    return 0;
}
template <class T>
int depth(const std::vector<T>& v) {
    return 1 + depth(v[0]);
}
int main() {
    std::vector<std::vector<int>> v(1, std::vector<int>(1));
    std::cout << depth(3) << depth(v) << '\n';
}
)cpp", "02\n"},
    {"SizeOfAnArrayByReference", Standard::Cpp98, std::nullopt, R"cpp(
template <class T, int N>
int size(T (&)[N]) {
    return N;
}
template <class T, int N>
T sum(const T (&a)[N]) {
    T s = T();
    for (int i = 0; i < N; i++) {
        s += a[i];
    }
    return s;
}
int main() {
    int a[] = {1, 2, 3};
    const double b[2] = {1.5, 2};
    std::cout << size(a) << size(b) << sum(a) << sum(b) << '\n';
}
)cpp", "3263.5\n"},
    {"DeduceFromAPointerToAFunction", Standard::Cpp98, std::nullopt, R"cpp(
template <class R, class A>
R call(R (*f)(A), A a) {
    return f(a);
}
int twice(int n) {
    return n * 2;
}
int main() {
    std::cout << call(twice, 4) << '\n';
}
)cpp", "8\n"},
    {"DeduceABaseClassOfTheArgument", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
struct Base {
    T value;
};
struct Mine : Base<int> {};
template <class T>
T get(const Base<T>& b) {
    return b.value;
}
int main() {
    Mine m;
    m.value = 9;
    std::cout << get(m) << '\n';
}
)cpp", "9\n"},
    {"AValueWhoseTypeIsAnotherParameter", Standard::Cpp98, std::nullopt, R"cpp(
template <class T, T V>
struct Constant {
    static const T value = V;
    typedef T value_type;
};
int main() {
    Constant<int, 5>::value_type a = Constant<int, 5>::value;
    std::cout << a << Constant<bool, true>::value << Constant<char, 'x'>::value << '\n';
}
)cpp", "51x\n"},
    {"VariableTemplate", Standard::Cpp14, Feature::VariableTemplates, R"cpp(
template <class T>
constexpr T pi = T(3.14159);
int main() {
    std::cout << pi<double> << ' ' << pi<int> << ' ' << pi<double> * 2 << '\n';
}
)cpp", "3.14159 3 6.28318\n"},
    {"VariableTemplateThatIsACondition", Standard::Cpp14, Feature::VariableTemplates, R"cpp(
template <class T>
constexpr bool is_big = sizeof(T) > 4;
template <class T>
const char* size_of() {
    return is_big<T> ? "big" : "small";
}
int main() {
    static_assert(!is_big<char>, "char is small");
    std::cout << is_big<int> << is_big<double> << size_of<long long>() << '\n';
}
)cpp", "01big\n"},
    {"VariableTemplateWithAValue", Standard::Cpp14, Feature::VariableTemplates, R"cpp(
template <int N>
constexpr int square = N * N;
int main() {
    int a[square<3>];
    std::cout << square<4> << ' ' << sizeof(a) / sizeof(a[0]) << '\n';
}
)cpp", "16 9\n"},
    {"VariableTemplateSpecialized", Standard::Cpp14, Feature::VariableTemplates, R"cpp(
struct Cow {};
template <class T>
constexpr bool is_cow = false;
template <>
constexpr bool is_cow<Cow> = true;
template <class T>
constexpr int depth = 0;
template <class T>
constexpr int depth<T*> = 1 + depth<T>;
int main() {
    std::cout << is_cow<int> << is_cow<Cow> << depth<int> << depth<int**> << '\n';
}
)cpp", "0102\n"},
    {"VariableTemplateThatChanges", Standard::Cpp14, Feature::VariableTemplates, R"cpp(
template <class T>
int made = 0;
template <class T>
struct Thing {
    Thing() { made<T> ++; }
};
int main() {
    Thing<int> a, b;
    Thing<char> c;
    std::cout << made<int> << made<char> << made<bool> << '\n';
}
)cpp", "210\n"},
    {"VariableTemplateInAClass", Standard::Cpp14, Feature::VariableTemplates, R"cpp(
struct Limits {
    template <class T>
    static constexpr int bytes = sizeof(T);
};
int main() {
    std::cout << Limits::bytes<int> << Limits::bytes<char> << '\n';
}
)cpp", "41\n"},
    {"VariableTemplateWithAText", Standard::Cpp17, Feature::VariableTemplates, R"cpp(
template <class T>
inline constexpr const char* name_of = "other";
template <>
inline constexpr const char* name_of<int> = "int";
int main() {
    std::cout << name_of<char> << ' ' << name_of<int> << '\n';
}
)cpp", "other int\n"},
    {"VariableTemplateInIfConstexpr", Standard::Cpp17, Feature::VariableTemplates, R"cpp(
template <class T>
constexpr bool is_text = false;
template <>
constexpr bool is_text<const char*> = true;
template <class T>
void show(T x) {
    if constexpr (is_text<T>) {
        std::cout << '"' << x << '"';
    } else {
        std::cout << x;
    }
}
int main() {
    show(3);
    show("hi");
    std::cout << '\n';
}
)cpp", "3\"hi\"\n"},
    {"TPointerWithConst", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
int count(T* first, T* last) {
    return last - first;
}
int main() {
    const int a[3] = {1, 2, 3};
    std::cout << count(a, a + 3) << '\n';
}
)cpp", "3\n"},
    {"TReferenceWithConst", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
void show(T& x) {
    std::cout << x;
}
int main() {
    const int a = 3;
    int b = 4;
    show(a);
    show(b);
    std::cout << '\n';
}
)cpp", "34\n"},
    {"TReferenceWithAConstObject", Standard::Cpp98, std::nullopt, R"cpp(
#include <string>
struct Cow {
    std::string name;
    std::string call() const { return name; }
};
template <class T>
void show(T& x) {
    std::cout << x.call();
}
int main() {
    const Cow a = {"Lola"};
    show(a);
    std::cout << '\n';
}
)cpp", "Lola\n"},
    {"ClassWithAConstArgument", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
struct Ref {
    T* p;
    T& get() { return *p; }
};
int main() {
    int a = 3;
    Ref<const int> r = {&a};
    Ref<int> w = {&a};
    w.get() = 5;
    std::cout << r.get() << '\n';
}
)cpp", "5\n"},
    {"IteratorOfConstAndNot", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
struct It {
    T* p;
    It(T* a) : p(a) {}
    T& operator*() const { return *p; }
    It& operator++() {
        ++p;
        return *this;
    }
    bool operator!=(const It& o) const { return p != o.p; }
};
struct Row {
    int v[3];
    typedef It<int> iterator;
    typedef It<const int> const_iterator;
    iterator begin() { return v; }
    iterator end() { return v + 3; }
    const_iterator begin() const { return v; }
    const_iterator end() const { return v + 3; }
};
int sum(const Row& r) {
    int s = 0;
    for (Row::const_iterator i = r.begin(); i != r.end(); ++i) {
        s += *i;
    }
    return s;
}
int main() {
    Row r = {{1, 2, 3}};
    for (Row::iterator i = r.begin(); i != r.end(); ++i) {
        *i *= 2;
    }
    std::cout << sum(r) << '\n';
}
)cpp", "12\n"},
    {"AliasOfAConstType", Standard::Cpp11, Feature::TypeAliases, R"cpp(
using Fixed = const int;
typedef const char* Text;
int main() {
    Fixed a = 3;
    Text t = "hi";
    std::cout << a << t << '\n';
}
)cpp", "3hi\n"},
    {"IsConst", Standard::Cpp11, std::nullopt, R"cpp(
#include <type_traits>
template <class T>
bool fixed(T&) {
    return std::is_const<T>::value;
}
int main() {
    const int a = 1;
    int b = 1;
    std::cout << fixed(a) << fixed(b) << std::is_same<const int, int>::value
              << std::is_same<std::remove_const<const int>::type, int>::value << '\n';
}
)cpp", "1001\n"},
    {"ResultAndArgumentsOfAFunction", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class F>
struct Arity;
template <class R, class... Args>
struct Arity<R (*)(Args...)> {
    static const int value = sizeof...(Args);
    typedef R result;
};
int f(int, char, double) {
    return 1;
}
template <class F>
int arity(F) {
    return Arity<F>::value;
}
int main() {
    Arity<int (*)(char)>::result r = 4;
    std::cout << arity(f) << r << '\n';
}
)cpp", "34\n"},
    {"ArraySizeByPartialSpecialization", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
struct Size {
    enum { value = 1 };
};
template <class T, int N>
struct Size<T[N]> {
    enum { value = N * Size<T>::value };
};
int main() {
    std::cout << Size<int>::value << Size<int[3]>::value << Size<int[2][4]>::value << '\n';
}
)cpp", "138\n"},
    {"StrippingConstReferencesAndPointers", Standard::Cpp11, std::nullopt, R"cpp(
template <class T>
struct Bare {
    typedef T type;
    static const char* kind() { return "plain"; }
};
template <class T>
struct Bare<T&> {
    typedef typename Bare<T>::type type;
    static const char* kind() { return "ref"; }
};
template <class T>
struct Bare<T&&> {
    typedef typename Bare<T>::type type;
    static const char* kind() { return "rref"; }
};
template <class T>
struct Bare<const T> {
    typedef typename Bare<T>::type type;
    static const char* kind() { return "const"; }
};
template <class T>
struct Bare<T*> {
    typedef typename Bare<T>::type type;
    static const char* kind() { return "ptr"; }
};
int main() {
    Bare<const int&>::type a = 1;
    a = 2;
    Bare<int* const>::type b = 3;
    std::cout << a << b << Bare<const int&>::kind() << Bare<int* const>::kind() << Bare<const int*>::kind()
              << Bare<int&&>::kind() << Bare<int>::kind() << '\n';
}
)cpp", "23refconstptrrrefplain\n"},
    {"MixedExplicitAndDeduced", Standard::Cpp11, Feature::VariadicTemplates, R"cpp(
template <class R, class... Args>
R sum_as(Args... args) {
    R total = 0;
    R all[] = {static_cast<R>(args)...};
    for (R x : all) total += x;
    return total;
}
template <class To, class From>
To as(From x) {
    return static_cast<To>(x);
}
int main() {
    std::cout << sum_as<double>(1, 2.5, 'a') << ' ' << as<int>(3.9) << ' ' << sum_as<int, double>(2.7) << '\n';
}
)cpp", "100.5 3 2\n"},
    {"AggregateDeduced", Standard::Cpp20, std::nullopt, R"cpp(
template <class T>
struct Pair2 {
    T a;
    T b;
};
template <class T, class U>
struct Two {
    T a;
    U b;
};
int main() {
    Pair2 p{1, 2};
    Two t{1, 2.5};
    Two u = {'a', true};
    std::cout << p.a + p.b << t.b << u.a << '\n';
}
)cpp", "32.5a\n"},
    {"MostSpecialOfSeveral", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
const char* f(T) {
    return "T";
}
template <class T>
const char* f(T*) {
    return "T*";
}
template <>
const char* f(int*) {
    return "int*";
}
const char* f(double) {
    return "double";
}
int main() {
    int a = 0;
    char c = 'c';
    std::cout << f(1) << f(&a) << f(&c) << f(1.5) << '\n';
}
)cpp", "Tint*T*double\n"},
    {"MembersOfASpecializationOutside", Standard::Cpp98, std::nullopt, R"cpp(
template <class T, class U>
struct Conv {
    T run(U u);
};
template <class T, class U>
T Conv<T, U>::run(U u) {
    return T(u);
}
template <class T>
struct Conv<T, char> {
    int run(char c);
};
template <class T>
int Conv<T, char>::run(char c) {
    return c - '0';
}
template <>
struct Conv<bool, bool> {
    int run(bool b);
};
int Conv<bool, bool>::run(bool b) {
    return b ? 11 : 22;
}
int main() {
    Conv<int, double> a;
    Conv<int, char> b;
    Conv<bool, bool> c;
    std::cout << a.run(3.5) << b.run('7') << c.run(true) << '\n';
}
)cpp", "3711\n"},
    {"SpecializationOfAMember", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
struct Show {
    void run(T x) { std::cout << x; }
    static int times;
};
template <class T>
int Show<T>::times = 1;
template <>
void Show<bool>::run(bool b) {
    std::cout << (b ? "yes" : "no");
}
template <>
int Show<bool>::times = 3;
int main() {
    Show<int> a;
    Show<bool> b;
    a.run(5);
    b.run(true);
    b.run(false);
    std::cout << Show<int>::times << Show<bool>::times << '\n';
}
)cpp", "5yesno13\n"},
    {"PointersToConstObjectsMadeByTemplates", Standard::Cpp14, std::nullopt, R"cpp(
#include <memory>
#include <vector>
template <class T>
T* copy_of(const T& x) {
    return new T(x);
}
template <class T>
const T* const_copy(const T& x) {
    return new const T(x);
}
int main() {
    std::unique_ptr<const int> a(new int(3));
    auto b = std::make_unique<const int>(4);
    std::shared_ptr<const int> c = std::make_shared<const int>(5);
    int* d = copy_of(6);
    const int* e = const_copy(7);
    std::cout << *a << *b << *c << *d << *e << '\n';
    delete d;
    delete e;
}
)cpp", "34567\n"},
    {"TheClassOfAConstArgument", Standard::Cpp11, std::nullopt, R"cpp(
namespace farm {
struct Cow {
    int age;
};
int years(const std::ostream&, const Cow& c) {
    return c.age;
}
template <class T>
struct Ref {
    T* p;
};
int look(Ref<const Cow> r) {
    return r.p->age;
}
}  // namespace farm
int main() {
    farm::Cow c = {4};
    farm::Ref<const farm::Cow> r = {&c};
    std::cout << look(r) << '\n';
}
)cpp", "4\n"},
    {"MembersOfATemplateDefinedOutsideWithANestedClass", Standard::Cpp98, std::nullopt, R"cpp(
template <class T>
struct List {
    struct Node {
        T value;
        Node* next;
        void show() const;
    };
    Node* first;
    int size() const;
};
template <class T>
void List<T>::Node::show() const {
    std::cout << value;
    if (next != 0) next->show();
}
template <class T>
int List<T>::size() const {
    int n = 0;
    for (const Node* p = first; p != 0; p = p->next) ++n;
    return n;
}
int main() {
    List<int>::Node b = {2, 0};
    List<int>::Node a = {1, &b};
    List<int> l = {&a};
    l.first->show();
    std::cout << l.size() << '\n';
}
)cpp", "122\n"},
    {"AClassThatInheritsFromItsOwnInstance", Standard::Cpp11, std::nullopt, R"cpp(
template <class Derived>
struct Counted {
    static int made;
    Counted() { ++made; }
    void hello() { static_cast<Derived*>(this)->say(); }
};
template <class Derived>
int Counted<Derived>::made = 0;
struct Cow : Counted<Cow> {
    void say() { std::cout << "moo"; }
};
struct Duck : Counted<Duck> {
    void say() { std::cout << "quack"; }
};
int main() {
    Cow a, b;
    Duck c;
    a.hello();
    c.hello();
    std::cout << Counted<Cow>::made << Cow::made << Duck::made << '\n';
}
)cpp", "mooquack221\n"},
    {"PoliciesAsParameters", Standard::Cpp11, std::nullopt, R"cpp(
struct Loud {
    static void say(const char* s) { std::cout << s << "!"; }
};
struct Quiet {
    static void say(const char* s) { std::cout << s; }
};
template <class Voice = Quiet, int Times = 1>
struct Greeter : private Voice {
    void greet() {
        for (int i = 0; i < Times; ++i) Voice::say("hi");
    }
};
int main() {
    Greeter<> a;
    Greeter<Loud, 2> b;
    a.greet();
    b.greet();
    std::cout << '\n';
}
)cpp", "hihi!hi!\n"},
    {"ATemplateInsideATemplate", Standard::Cpp11, Feature::Auto, R"cpp(
template <class T>
struct Shelf {
    template <class U>
    struct Slot {
        T a;
        U b;
    };
    template <class U>
    Slot<U> put(T a, U b) {
        return Slot<U>{a, b};
    }
    template <class U>
    U as() const {
        return U(value);
    }
    T value;
};
int main() {
    Shelf<int> s = {65};
    auto slot = s.put(1, 2.5);
    Shelf<int>::Slot<char> other = {2, 'x'};
    std::cout << slot.a << slot.b << other.b << s.as<char>() << '\n';
}
)cpp", "12.5xA\n"},
    {"ADependentTemplateName", Standard::Cpp11, std::nullopt, R"cpp(
template <class T>
int first_as_int(const T& x) {
    return x.template as<int>() + typename T::Extra(1);
}
struct Box {
    typedef int Extra;
    double v;
    template <class U>
    U as() const {
        return U(v);
    }
};
int main() {
    Box b = {3.7};
    std::cout << first_as_int(b) << '\n';
}
)cpp", "4\n"},
    {"TheDefaultArgumentUsesTheOnesBefore", Standard::Cpp11, std::nullopt, R"cpp(
template <class T, class U = T*, int N = sizeof(T)>
struct S {
    U p;
    int size() { return N; }
};
int main() {
    int a = 5;
    S<int> s = {&a};
    S<char, int> t = {7};
    std::cout << *s.p << s.size() << t.p << t.size() << '\n';
}
)cpp", "5471\n"},
};

const Mistake kMistakes[] = {
    {"SpecializationTwice", Standard::Cpp98, R"cpp(
template <class T>
struct Box {};
template <>
struct Box<int> {
    int a;
};
template <>
struct Box<int> {
    int b;
};
int main() {
    Box<int> b;
}
)cpp", DiagCode::Redefinition},
    {"SpecializationAfterItsUse", Standard::Cpp98, R"cpp(
template <class T>
struct Box {
    T a;
};
Box<int> first;
template <>
struct Box<int> {
    int b;
};
int main() {}
)cpp", DiagCode::Redefinition},
    {"SpecializationOfAFunctionAfterItsUse", Standard::Cpp98, R"cpp(
template <class T>
int f(T) {
    return 1;
}
int main() {
    return f(1);
}
template <>
int f(int) {
    return 2;
}
)cpp", DiagCode::Redefinition},
    {"SpecializationOfNothing", Standard::Cpp98, R"cpp(
template <>
struct Box<int> {
    int b;
};
int main() {}
)cpp", DiagCode::UnknownType},
    {"TwoSpecializationsForTheSame", Standard::Cpp98, R"cpp(
template <class A, class B>
struct Two {
    int n;
};
template <class A>
struct Two<A, int> {
    int n;
};
template <class B>
struct Two<int, B> {
    int n;
};
int main() {
    Two<int, int> t;
}
)cpp", DiagCode::AmbiguousCall},
    {"SpecializationOfAFunctionThatFitsNone", Standard::Cpp98, R"cpp(
template <class T>
T twice(T a) {
    return a + a;
}
template <>
int twice(double a) {
    return 1;
}
int main() {}
)cpp", DiagCode::TemplateDeduction},
    {"AMistakeInASpecializationThatNobodyUses", Standard::Cpp98, R"cpp(
template <class T>
struct Box {
    T a;
};
template <>
struct Box<bool> {
    int get() { return missing; }
};
int main() {}
)cpp", DiagCode::UnknownIdentifier},
    {"TooManyArguments", Standard::Cpp98, R"cpp(
template <class T>
struct Box {
    T a;
};
template <>
struct Box<int, int> {};
int main() {}
)cpp", DiagCode::TemplateDeduction},
    {"VariableTemplateWithTheWrongThing", Standard::Cpp14, R"cpp(
template <class T>
constexpr T pi = T(3.14);
int main() {
    return pi<5>;
}
)cpp", DiagCode::UnsupportedSyntax},
    {"ChangeWhatAPointerToConstPointsTo", Standard::Cpp11, R"cpp(
int main() {
    auto p = new const int(3);
    *p = 4;
    delete p;
}
)cpp", DiagCode::NotAssignable},
    {"DefaultTypeThatIsConst", Standard::Cpp11, R"cpp(
template <class T, class U = const T*>
struct S {
    U p;
};
int main() {
    int a = 5;
    S<int> s = {&a};
    *s.p = 6;
}
)cpp", DiagCode::NotAssignable},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Specializations, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Specializations, Mistakes, testing::ValuesIn(kMistakes), row_name);
