/// @file ObjectsTest.cpp
/// @brief Objects that functions and `new` create, and references as members.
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
    {"ObjectsThatAFunctionReturns", Standard::Cpp98, std::nullopt, R"cpp(
struct Loud {
    int n;
    explicit Loud(int n) : n(n) { std::cout << '+' << n; }
    Loud(const Loud& o) : n(o.n) { std::cout << 'c' << n; }
    ~Loud() { std::cout << '-' << n; }
    Loud twice() const { return Loud(n * 2); }
    Loud operator+(const Loud& o) const { return Loud(n + o.n); }
};
Loud make(int n) {
    return Loud(n);
}
Loud pass(int n) {
    return make(n);
}
Loud pick(int n) {
    if (n > 5) return make(n);
    return Loud(n).twice();
}
void take(Loud x) {
    std::cout << '(' << x.n << ')';
}
int main() {
    { Loud a = make(1); }
    std::cout << '\n';
    { Loud b = pass(2); }
    std::cout << '\n';
    { Loud c = pick(3); }
    std::cout << '\n';
    { Loud d = pick(6); }
    std::cout << '\n';
    take(Loud(7));
    std::cout << '\n';
    take(make(8));
    std::cout << '\n';
    Loud e(1), f(2);
    std::cout << (e + f).n << '\n';
}
)cpp", "+1-1\n+2-2\n+3+6-3-6\n+6-6\n+7(7)-7\n+8(8)-8\n+1+2+33\n-3-2-1"},
    {"ObjectsThatAreReturnedWithATypeFoundOut", Standard::Cpp14, std::nullopt, R"cpp(
struct Loud {
    int n;
    explicit Loud(int n) : n(n) { std::cout << '+' << n; }
    Loud(const Loud& o) : n(o.n) { std::cout << 'c' << n; }
    ~Loud() { std::cout << '-' << n; }
};
auto make(int n) {
    return Loud(n);
}
auto pass(int n) {
    return make(n);
}
int main() {
    { auto a = make(1); }
    auto f = [](int n) { return Loud{n}; };
    { Loud b = f(2); }
    { Loud c = pass(3); }
    auto g = [&](int n) { return [n] { return Loud(n); }; };
    { Loud d = g(4)(); }
    std::cout << '\n';
}
)cpp", "+1-1+2-2+3-3+4-4\n"},
    {"AnObjectThatCannotBeCopied", Standard::Cpp17, std::nullopt, R"cpp(
struct Only {
    int n;
    explicit Only(int n) : n(n) {}
    Only(const Only&) = delete;
    Only& operator=(const Only&) = delete;
};
Only make(int n) {
    return Only(n);
}
Only pass(int n) {
    return make(n + 1);
}
int main() {
    Only a = pass(1);
    std::cout << a.n << make(5).n << '\n';
}
)cpp", "25\n"},
    {"ANewAggregate", Standard::Cpp11, Feature::Nullptr, R"cpp(
#include <string>
#include <vector>
struct Node {
    int value;
    Node* next;
};
struct Cow {
    std::string name;
    int age = 3;
};
int main() {
    Node* list = nullptr;
    for (int i = 1; i <= 3; ++i) list = new Node{i, list};
    while (list != nullptr) {
        std::cout << list->value;
        Node* next = list->next;
        delete list;
        list = next;
    }
    Node* one = new Node{7};
    std::cout << one->value << (one->next == nullptr);
    delete one;
    auto* v = new std::vector<int>{1, 2, 3};
    std::cout << v->size();
    delete v;
    Node* many = new Node[2]{};
    std::cout << many[1].value;
    delete[] many;
    std::string* s = new std::string{"hi"};
    std::cout << *s << '\n';
    delete s;
}
)cpp", "3217130hi\n"},
    {"ANewAggregateWithNames", Standard::Cpp20, Feature::DesignatedInitializers, R"cpp(
#include <string>
struct Cow {
    std::string name = "none";
    int age = 3;
};
int main() {
    const Cow* a = new Cow{.name = "Lola"};
    Cow* b = new Cow{"Mu", 5};
    std::cout << a->name << a->age << b->name << b->age << '\n';
    delete a;
    delete b;
}
)cpp", "Lola3Mu5\n"},
    {"AReferenceAsAMember", Standard::Cpp98, std::nullopt, R"cpp(
struct Counter {
    int& total;
    explicit Counter(int& t) : total(t) { ++total; }
    ~Counter() { --total; }
    void add(int n) { total += n; }
    int now() const { return total; }
};
int main() {
    int n = 5;
    {
        Counter c(n);
        c.add(10);
        std::cout << c.now() << n << c.total;
        c.total = 7;
        std::cout << n;
    }
    std::cout << n << sizeof(Counter) << '\n';
}
)cpp", "161616768\n"},
    {"AConstObjectChangesWhatItsReferenceRefersTo", Standard::Cpp98, std::nullopt, R"cpp(
struct View {
    int& n;
    View(int& x) : n(x) {}
};
int main() {
    int a = 1;
    const View v(a);
    v.n = 9;
    std::cout << a << '\n';
}
)cpp", "9\n"},
    {"ReferencesToObjects", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <string>
#include <vector>
struct Cow {
    std::string name;
    int milk;
};
class Milker {
public:
    Milker(std::vector<Cow>& herd, const std::string& who) : herd_(herd), who_(who) {}
    int all() {
        int t = 0;
        for (Cow& c : herd_) {
            t += c.milk;
            c.milk = 0;
        }
        return t;
    }
    const std::string& who() const { return who_; }

private:
    std::vector<Cow>& herd_;
    const std::string& who_;
};
int main() {
    std::vector<Cow> herd;
    herd.push_back(Cow{"Lola", 3});
    herd.push_back(Cow{"Mu", 4});
    std::string ana = "Ana";
    Milker m(herd, ana);
    std::cout << m.all() << m.all() << m.who() << herd[0].milk << '\n';
}
)cpp", "70Ana0\n"},
    {"AnAggregateWithReferences", Standard::Cpp14, std::nullopt, R"cpp(
struct Two {
    int& a;
    const int& b;
    int c = 3;
};
int main() {
    int x = 1, y = 2;
    Two t{x, y};
    t.a = 5;
    y = 6;
    std::cout << x << t.b << t.c;
    Two u = t;
    u.a = 8;
    std::cout << x << t.a << (&u.a == &x) << '\n';
}
)cpp", "563881\n"},
    {"AReferenceToABaseAndAVirtualCall", Standard::Cpp11, std::nullopt, R"cpp(
struct Animal {
    virtual int legs() const { return 0; }
    virtual ~Animal() {}
};
struct Cow : Animal {
    int legs() const override { return 4; }
};
struct Farm {
    const Animal& first;
    explicit Farm(const Animal& a) : first(a) {}
    int legs() const { return first.legs(); }
};
int main() {
    Cow c;
    Farm f(c);
    std::cout << f.legs() << f.first.legs() << '\n';
}
)cpp", "44\n"},
    {"ALockMadeByHand", Standard::Cpp11, std::nullopt, R"cpp(
#include <mutex>
class Guard {
    std::mutex& m;

public:
    explicit Guard(std::mutex& x) : m(x) { m.lock(); }
    ~Guard() { m.unlock(); }
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;
};
int main() {
    std::mutex m;
    {
        Guard g(m);
        std::cout << m.try_lock();
    }
    std::cout << m.try_lock() << '\n';
    m.unlock();
}
)cpp", "01\n"},
    {"ATemplateWithAReference", Standard::Cpp11, Feature::Auto, R"cpp(
template <class T>
struct Ref {
    T& r;
    explicit Ref(T& x) : r(x) {}
    T& get() { return r; }
    operator T&() { return r; }
};
template <class F>
struct Twice {
    F& f;
    int operator()(int x) { return f(f(x)); }
};
int add(int& x) {
    return ++x;
}
int main() {
    int n = 1;
    Ref<int> a(n);
    a.get() = 5;
    add(a);
    auto inc = [](int x) { return x + 3; };
    Twice<decltype(inc)> t{inc};
    std::cout << n << t(1) << '\n';
}
)cpp", "67\n"},
    {"AListOfReferencesInOrder", Standard::Cpp17, Feature::StructuredBindings, R"cpp(
struct Point {
    int x, y;
};
struct Both {
    Point& p;
    int& n;
};
int main() {
    Point p{1, 2};
    int k = 3;
    auto [q, m] = Both{p, k};
    q.x = 7;
    m = 9;
    std::cout << p.x << k << '\n';
}
)cpp", "79\n"},
    {"AReferenceToAFunctionAndToAnArray", Standard::Cpp11, Feature::RangeFor, R"cpp(
int twice(int x) {
    return 2 * x;
}
struct Uses {
    int (&list)[3];
    int (*f)(int);
    int sum() const {
        int t = 0;
        for (int i : list) t += f(i);
        return t;
    }
};
int main() {
    int a[3] = {1, 2, 3};
    Uses u{a, twice};
    a[0] = 5;
    std::cout << u.sum() << '\n';
}
)cpp", "20\n"},
    {"AReferenceWithADefaultValue", Standard::Cpp11, std::nullopt, R"cpp(
int limit = 4;
struct S {
    int& l = limit;
    int n = l + 1;
};
struct R {
    int& l = limit;
    R() {}
    explicit R(int& o) : l(o) {}
};
int main() {
    S s;
    R r;
    int k = 1;
    R q(k);
    s.l = 6;
    q.l = 2;
    std::cout << limit << s.n << r.l << k << '\n';
}
)cpp", "6562\n"},
    {"AnRvalueReferenceAsAMember", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <vector>
struct Holder {
    std::vector<int>&& s;
    explicit Holder(std::vector<int>&& x) : s(std::move(x)) {}
    std::vector<int> take() { return std::move(s); }
};
int main() {
    std::vector<int> a = {1, 2};
    Holder h(std::move(a));
    std::cout << h.s.size();
    std::cout << h.take().size();
    std::cout << a.size() << '\n';
}
)cpp", "220\n"},
    {"AMemberThatComparesByReference", Standard::Cpp20, Feature::ThreeWayComparison, R"cpp(
struct W {
    int& n;
    bool operator==(const W& o) const { return n == o.n; }
    auto operator<=>(const W& o) const { return n <=> o.n; }
};
int main() {
    int a = 1, b = 2;
    W x{a}, y{b};
    std::cout << (x == y) << (x < y);
    b = 1;
    std::cout << (x == y) << '\n';
}
)cpp", "011\n"},
};

const Mistake kMistakes[] = {
    {"AReferenceMemberThatRefersToNothing", Standard::Cpp11, R"cpp(
struct S {
    int& r;
    S() {}
};
int main() {
    S s;
}
)cpp", DiagCode::UninitializedConst},
    {"AnAggregateThatLeavesAReferenceOut", Standard::Cpp11, R"cpp(
struct S {
    int a;
    int& r;
};
int main() {
    S s{1};
}
)cpp", DiagCode::UninitializedConst},
    {"AnObjectWithoutAValueForItsReference", Standard::Cpp11, R"cpp(
struct S {
    int& r;
};
int main() {
    S s;
}
)cpp", DiagCode::UninitializedConst},
    {"AMemberThatRefersToATemporary", Standard::Cpp11, R"cpp(
struct S {
    const int& r;
    S() : r(5) {}
};
int main() {
    S s;
}
)cpp", DiagCode::ReferenceNeedsLvalue},
    {"AMemberThatRefersToATemporaryObject", Standard::Cpp11, R"cpp(
#include <string>
struct S {
    const std::string& r;
    S() : r(std::string("hay")) {}
};
int main() {
    S s;
}
)cpp", DiagCode::ReferenceNeedsLvalue},
    {"ChangeAConstantThroughAMember", Standard::Cpp11, R"cpp(
struct S {
    const int& r;
    S(int& x) : r(x) {}
};
int main() {
    int n = 1;
    S s(n);
    s.r = 2;
}
)cpp", DiagCode::NotAssignable},
    {"AssignAnObjectWithAReference", Standard::Cpp11, R"cpp(
struct S {
    int& r;
};
int main() {
    int a = 1, b = 2;
    S x{a}, y{b};
    x = y;
}
)cpp", DiagCode::DeletedFunction},
    {"AssignAnObjectWithAConstantMember", Standard::Cpp11, R"cpp(
struct S {
    const int r;
};
int main() {
    S x{1}, y{2};
    x = y;
}
)cpp", DiagCode::DeletedFunction},
    {"AReferenceMemberOfAnotherType", Standard::Cpp11, R"cpp(
struct S {
    double& r;
    S(int& x) : r(x) {}
};
int main() {
    int n = 1;
    S s(n);
}
)cpp", DiagCode::ReferenceNeedsLvalue},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Objects, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Objects, Mistakes, testing::ValuesIn(kMistakes), row_name);
