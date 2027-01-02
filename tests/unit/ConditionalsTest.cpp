/// @file ConditionalsTest.cpp
/// @brief Tests of ?:, && and || with objects, and of variables declared in a condition.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramTable.hpp"

using namespace cppi;
using cppi_test::row_name;
using cppi_test::Sample;
using cppi_test::Samples;

namespace {

// clang-format off: each program is formatted on its own
const Sample kSamples[] = {
    {"AConditionThatStopsEarlyLeavesNothingToDestroy", Standard::Cpp98, std::nullopt, R"cpp(
struct Box {
    int n;
    Box(int x) : n(x) { std::cout << '+' << n; }
    Box(const Box& o) : n(o.n) { std::cout << 'c'; }
    ~Box() { std::cout << '-' << n; }
    bool ok() const { return n > 0; }
};
int main() {
    int x = 0;
    if (x > 0 && Box(1).ok()) std::cout << 'y';
    std::cout << ' ';
    if (x == 0 || Box(2).ok()) std::cout << 'z';
    std::cout << ' ';
    if (x == 0 && Box(3).ok()) std::cout << 'w';
    std::cout << ' ';
    if (Box(4).ok() && (x > 0 || Box(5).ok()) && x > 0 && Box(6).ok()) std::cout << 'v';
    std::cout << ' ';
    bool both = x > 0 && Box(7).ok();
    std::cout << both << ' ';
    while (x < 3 && Box(x + 1).ok()) ++x;
}
)cpp", " z +3-3w +4+5-5-4 0 +1-1+2-2+3-3"},
    {"EachSideOfAConditionalDestroysOnlyWhatItMade", Standard::Cpp98, std::nullopt, R"cpp(
struct Box {
    int n;
    Box(int x) : n(x) { std::cout << '+' << n; }
    Box(const Box& o) : n(o.n) { std::cout << 'c'; }
    ~Box() { std::cout << '-' << n; }
};
int twice(const Box& b) {
    return b.n * 2;
}
int main() {
    for (int x = 0; x < 3; ++x) {
        int n = x > 0 ? Box(3).n : Box(4).n;
        std::cout << '=' << n << ' ';
        std::cout << (x == 0 ? twice(Box(5)) : x == 1 ? twice(Box(6)) + twice(Box(7)) : 0) << ' ';
    }
}
)cpp", "+4-4=4 +510 -5+3-3=3 +6+726 -7-6+3-3=3 0 "},
    {"AConditionalGivesAnObjectWithoutCopyingIt", Standard::Cpp11, std::nullopt, R"cpp(
struct Box {
    int n;
    Box(int x) : n(x) { std::cout << '+' << n; }
    Box(const Box& o) : n(o.n) { std::cout << 'c'; }
    ~Box() { std::cout << '-' << n; }
};
Box make(int x) {
    return Box(x);
}
Box sum(const Box& a, const Box& b) {
    return Box(a.n + b.n);
}
Box five(5);
Box f(int x) {
    return x < 0 ? make(1) : make(2);
}
Box g(int x) {
    return x < 0 ? sum(make(1), five) : x == 0 ? Box(7) : make(2);
}
int main() {
    std::cout << f(-1).n << f(1).n << ' ' << g(-1).n << ' ' << g(1).n << ' ' << g(0).n << '\n';
    bool yes = true;
    Box a = yes ? make(3) : make(4);
    Box b = !yes ? Box(5) : Box(6);
    Box c = yes ? sum(a, b) : make(8);
    std::cout << a.n << b.n << c.n << '\n';
    std::cout << (yes ? make(8) : make(9)).n << '\n';
}
)cpp", "+5+11+22 +1+6-16 +22 +77\n-7-2-6-2-1+3+6+9369\n+88\n-8-9-6-3-5"},
    {"AConditionalBetweenAnObjectThatStaysAndANewOne", Standard::Cpp11, std::nullopt, R"cpp(
struct Box {
    int n;
    Box(int x) : n(x) { std::cout << '+' << n; }
    Box(const Box& o) : n(o.n) { std::cout << 'c'; }
    Box(Box&& o) : n(o.n) {
        o.n = 0;
        std::cout << 'm';
    }
    ~Box() { std::cout << '-' << n; }
};
Box make(int x) {
    return Box(x);
}
int read(const Box& b) {
    return b.n;
}
int main() {
    Box kept(1);
    for (int i = 0; i < 2; ++i) {
        std::cout << read(i == 0 ? kept : make(2)) << read(i == 1 ? make(3) : kept) << ' ';
        Box other = i == 0 ? kept : make(4);
        Box third = i == 0 ? Box(5) : kept;
        std::cout << other.n << third.n << ' ';
    }
    Box& same = kept.n == 1 ? kept : kept;
    same.n = 9;
    std::cout << kept.n << ' ';
    Box moved = kept.n == 9 ? std::move(kept) : std::move(same);
    std::cout << moved.n << kept.n << '\n';
}
)cpp", "+1c1c1 -1-1c+515 -5-1+22+33 -3-2+4c41 -1-49 m90\n-9-0"},
    {"AConditionalBetweenAStringAndAText", Standard::Cpp98, std::nullopt, R"cpp(
#include <string>
std::string name(int n) {
    std::string known = "Ana";
    return n == 0 ? known : n == 1 ? "nobody" : known + "s";
}
int main() {
    for (int i = 0; i < 3; ++i) std::cout << name(i) << ' ';
    std::string a = "x";
    std::string b = a.size() > 1 ? a : "short";
    std::string c = a.size() == 1 ? a + a : std::string("long");
    std::string d = a.empty() ? "none" : a;
    std::cout << b << c << d << (a == "x" ? std::string("yes") : "no") << (a == "x" ? "si" : std::string("no"));
    std::string word = "hay";
    for (int i = 0; i < 4; ++i) {
        if (i + 1 < 3 && word.substr(i, 2) == "ay") std::cout << i;
    }
}
)cpp", "Ana nobody Anas shortxxxyessi1"},
    {"AConditionalChoosesOneOfTwoObjectsToChange", Standard::Cpp98, std::nullopt, R"cpp(
struct Counter {
    int n;
    Counter() : n(0) {}
    void add(int k) { n += k; }
    ~Counter() {}
};
int main() {
    Counter odd, even;
    for (int i = 1; i < 6; ++i) (i % 2 != 0 ? odd : even).add(i);
    std::cout << odd.n << even.n;
}
)cpp", "96"},
    {"TemporariesOfAConditionalInsideACall", Standard::Cpp11, std::nullopt, R"cpp(
struct Note {
    int n;
    Note(int x) : n(x) { std::cout << '+' << n; }
    Note(const Note& o) : n(o.n) { std::cout << 'c'; }
    ~Note() { std::cout << '-' << n; }
    Note operator+(const Note& o) const { return Note(n + o.n); }
};
int by_value(Note a) {
    return a.n * 10;
}
int main() {
    bool t = true;
    Note four(4), five(5);
    Note sum = four + (!t ? Note(3) : four + five);
    std::cout << sum.n << ' ';
    std::cout << by_value(t ? Note(6) : Note(7)) + by_value(!t ? Note(8) : sum);
}
)cpp", "+4+5+9+13-913 +6c190-13-6-13-5-4"},
    {"AGlobalThatAConditionalCreates", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
struct Box {
    int n;
    Box(int x) : n(x) { std::cout << '+' << n; }
    Box(const Box& o) : n(o.n) { std::cout << 'c'; }
    ~Box() { std::cout << '-' << n; }
};
Box make(int x) {
    return Box(x);
}
bool yes = true;
Box first = yes ? make(3) : make(4);
Box second = !yes ? make(3) : first;
Box third = yes ? first.n == 3 ? Box(5) : Box(6) : Box(7);
int main() {
    std::cout << ' ' << first.n << second.n << third.n << ' ';
}
)cpp", "+3c+5 335 -5-3-3"},
    {"ABaseChosenBetweenTwoDerivedClasses", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
struct Animal {
    virtual ~Animal() {}
    virtual void speak() const { std::cout << "..."; }
};
struct Dog : Animal {
    void speak() const override { std::cout << "woof "; }
};
int main() {
    Animal any;
    Dog dog;
    for (int i = 0; i < 2; ++i) (i == 1 ? dog : any).speak();
    Animal& chosen = true ? dog : any;
    chosen.speak();
    (true ? any : dog).speak();
}
)cpp", "...woof woof ..."},
    {"SmartPointersAndWhatMayBeNothingInAConditional", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
#include <optional>
#include <string>
struct Cow {
    int n;
    explicit Cow(int x) : n(x) {}
    ~Cow() { std::cout << '~' << n; }
};
std::unique_ptr<Cow> buy(int n) {
    return n > 0 ? std::make_unique<Cow>(n) : nullptr;
}
std::optional<std::string> name(int n) {
    return n > 0 ? std::optional<std::string>("Cow " + std::to_string(n)) : std::nullopt;
}
auto either(bool b) {
    return b ? Cow(7) : Cow(8);
}
int main() {
    auto a = buy(3);
    auto b = buy(0);
    std::cout << (a ? a->n : 0) << (b ? b->n : 0) << ' ' << name(4).value_or("none") << ' ' << name(0).value_or("none")
              << ' ';
    std::cout << either(true).n << either(false).n << ' ';
}
)cpp", "30 Cow 4 none 78 ~8~7~3"},
    {"ObjectsDeclaredInACondition", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
struct Cow {
    int n;
    Cow(int x) : n(x) {}
    ~Cow() { std::cout << '~' << n; }
};
std::unique_ptr<Cow> make(int n) {
    if (n == 0) return std::unique_ptr<Cow>();
    return std::make_unique<Cow>(n);
}
struct Flag {
    int n;
    Flag(int x) : n(x) {}
    ~Flag() { std::cout << '!' << n; }
    operator bool() const { return n > 0; }
};
int main() {
    if (auto p = make(1)) {
        std::cout << p->n;
    } else {
        std::cout << "no";
    }
    if (auto p = make(0))
        std::cout << p->n;
    else
        std::cout << "no" << (p == nullptr);
    std::cout << ' ';
    int left = 3;
    while (Flag f = Flag(--left)) {
        std::cout << f.n;
        if (f.n == 1) continue;
        std::cout << '.';
    }
    std::cout << ' ';
    while (Flag f = Flag(5)) {
        std::cout << f.n;
        break;
    }
}
)cpp", "1~1no1 2.!21!1!0 5!5"},
    {"AnObjectDeclaredInASwitch", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
struct Kind {
    int n;
    Kind(int x) : n(x) {}
    ~Kind() { std::cout << '~' << n; }
    operator int() const { return n; }
};
int main() {
    switch (Kind k = Kind(2)) {
        case 1: std::cout << "one"; break;
        case 2: std::cout << "two" << k.n; break;
        default: std::cout << "other";
    }
    std::cout << '.';
}
)cpp", "two2~2."},
    {"AReturnInsideAnIfThatDeclaresAnObject", Standard::Cpp17, Feature::IfInitializers, R"cpp(
#include <iostream>
#include <memory>
#include <string>
struct Cow {
    std::string name;
    ~Cow() { std::cout << '~' << name; }
};
std::shared_ptr<Cow> find(int n) {
    if (n < 1) return nullptr;
    auto c = std::make_shared<Cow>();
    c->name = "Lola";
    return c;
}
std::string name(int n) {
    if (auto c = find(n)) return c->name;
    return "nobody";
}
int main() {
    std::cout << name(1) << name(0);
    if (std::string s = name(1); s.size() == 4) std::cout << s;
}
)cpp", "~LolaLolanobody~LolaLola"},
    {"AnExceptionLeavesAnIfThatDeclaresAnObject", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
struct Cow {
    ~Cow() { std::cout << "~"; }
};
int main() {
    try {
        if (auto c = std::make_unique<Cow>()) throw 1;
    } catch (int n) {
        std::cout << n;
    }
}
)cpp", "~1"},
    {"ClassesThatOwnOneAnother", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
#include <vector>
struct Calf;
struct Cow {
    std::shared_ptr<Calf> calf;
    ~Cow() { std::cout << "~cow"; }
};
struct Calf {
    std::weak_ptr<Cow> mother;
    ~Calf() { std::cout << "~calf"; }
};
struct Tree;
struct Forest {
    std::vector<Tree> trees;
    int count() const { return trees.size(); }
};
struct Tree {
    int n;
    Forest around;
    ~Tree() { std::cout << "~t" << n; }
};
int main() {
    auto cow = std::make_shared<Cow>();
    cow->calf = std::make_shared<Calf>();
    cow->calf->mother = cow;
    std::cout << cow.use_count() << cow->calf.use_count();
    Forest f;
    f.trees.reserve(2);
    f.trees.emplace_back();
    f.trees[0].n = 1;
    f.trees[0].around.trees.emplace_back();
    f.trees[0].around.trees[0].n = 2;
    std::cout << f.count() << f.trees[0].around.count();
}
)cpp", "1111~t1~t2~cow~calf"},
    {"WhatAClassHidesInAnother", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
struct Parts;
struct PartsEnd {
    void operator()(Parts* p) const;
};
class Barn {
public:
    Barn();
    ~Barn();
    int size() const;

private:
    Parts* parts_;
};
struct Parts {
    int size;
    ~Parts() { std::cout << "~parts"; }
};
Barn::Barn() : parts_(new Parts{4}) {}
Barn::~Barn() {
    delete parts_;
}
int Barn::size() const {
    return parts_->size;
}
int main() {
    Barn b;
    std::cout << b.size();
}
)cpp", "4~parts"},
    {"AUniquePointerToAClassDefinedLater", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
class Barn {
public:
    Barn();
    ~Barn();
    int size() const;

private:
    struct Parts;
    std::unique_ptr<Parts> parts_;
};
struct Barn::Parts {
    int size;
    ~Parts() { std::cout << "~parts"; }
};
Barn::Barn() : parts_(new Parts{4}) {}
Barn::~Barn() {}
int Barn::size() const {
    return parts_->size;
}
int main() {
    Barn b;
    std::cout << b.size();
}
)cpp", "4~parts"},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Conditionals, Samples, testing::ValuesIn(kSamples), row_name);
