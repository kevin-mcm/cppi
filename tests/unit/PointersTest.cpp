/// @file PointersTest.cpp
/// @brief Tests of std::unique_ptr, std::shared_ptr, std::weak_ptr and std::function.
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
    {"ASmartPointerAndNullptr", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
struct Cow {
    int n;
    Cow(int x) : n(x) {}
    ~Cow() { std::cout << '~' << n; }
};
std::unique_ptr<Cow> maybe(bool yes) {
    if (yes) return std::make_unique<Cow>(1);
    return nullptr;
}
int main() {
    auto a = maybe(true);
    auto b = maybe(false);
    std::cout << (a != nullptr) << (b == nullptr) << (nullptr == a);
    a = nullptr;
    std::cout << (a == nullptr);
    std::unique_ptr<Cow> c = nullptr;
    c = std::make_unique<Cow>(2);
    std::cout << (c ? c->n : 0);
    c.reset();
    c.swap(a);
    std::cout << (c == a);
}
)cpp", "110~112~21"},
    {"ASharedPointerAndNullptr", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
struct Cow {
    int n;
    Cow(int x) : n(x) {}
    ~Cow() { std::cout << '~' << n; }
};
int main() {
    std::shared_ptr<Cow> a = nullptr;
    std::cout << a.use_count() << (a == nullptr);
    a = std::make_shared<Cow>(3);
    auto b = a;
    std::cout << a.use_count() << (a == b) << (a != b) << a.get()->n;
    a = nullptr;
    std::cout << b.use_count() << (a == b);
    b.reset(new Cow(4));
    std::cout << b->n;
    std::shared_ptr<Cow> c(std::make_unique<Cow>(5));
    std::cout << c->n << c.use_count();
    c = std::make_unique<Cow>(6);
    std::cout << c->n;
    c = b;
    std::cout << b.use_count();
    c = std::move(b);
    std::cout << c.use_count() << (b == nullptr);
}
)cpp", "01210310~3451~56~6211~4"},
    {"AWeakPointerDoesNotKeepTheObject", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
struct Cow {
    int n;
    Cow(int x) : n(x) {}
    ~Cow() { std::cout << '~' << n; }
};
int main() {
    std::weak_ptr<Cow> w;
    std::cout << w.expired() << w.use_count();
    {
        auto a = std::make_shared<Cow>(1);
        w = a;
        std::cout << w.expired() << w.use_count() << a.use_count();
        if (auto b = w.lock()) std::cout << b->n << w.use_count();
    }
    std::cout << w.expired() << (w.lock() == nullptr);
    try {
        std::shared_ptr<Cow> c(w);
    } catch (const std::bad_weak_ptr& e) {
        std::cout << ' ' << e.what();
    }
}
)cpp", "1001112~111 bad_weak_ptr"},
    {"TwoObjectsThatKnowEachOther", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
#include <string>
struct Calf;
struct Cow {
    std::string name;
    std::shared_ptr<Calf> calf;
    ~Cow() { std::cout << '~' << name; }
};
struct Calf {
    std::weak_ptr<Cow> mother;
    ~Calf() { std::cout << "~calf of " << mother.lock().use_count(); }
};
int main() {
    auto cow = std::make_shared<Cow>();
    cow->name = "Lola";
    cow->calf = std::make_shared<Calf>();
    cow->calf->mother = cow;
    std::cout << cow.use_count() << cow->calf.use_count() << cow->calf->mother.lock()->name;
}
)cpp", "11Lola~Lola~calf of 0"},
    {"AWeakPointerToABase", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
struct Animal {
    virtual ~Animal() { std::cout << "~a"; }
    virtual int legs() const { return 4; }
};
struct Hen : Animal {
    ~Hen() { std::cout << "~h"; }
    int legs() const override { return 2; }
};
int main() {
    auto hen = std::make_shared<Hen>();
    std::weak_ptr<Animal> w = hen;
    std::shared_ptr<Animal> a = w.lock();
    std::cout << a->legs() << w.use_count();
    hen.reset();
    std::cout << w.use_count();
    std::weak_ptr<Animal> v = w;
    a = nullptr;
    std::cout << v.expired() << w.expired();
    w.reset();
    v.swap(w);
}
)cpp", "221~h~a11"},
    {"ManyArgumentsForASmartPointer", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
#include <string>
struct Field {
    int a;
    int b;
    double c;
    char d;
    std::string e;
    Field(int a, int b, double c, char d, std::string e) : a(a), b(b), c(c), d(d), e(e) {}
};
int main() {
    auto p = std::make_unique<Field>(1, 2, 3.5, 'x', "corn");
    auto q = std::make_shared<Field>(4, 5, 6.5, 'y', "wheat");
    std::cout << p->a << p->b << p->c << p->d << p->e << q->a << q->b << q->c << q->d << q->e;
}
)cpp", "123.5xcorn456.5ywheat"},
    {"AFunctionWithoutATarget", Standard::Cpp11, Feature::Nullptr, R"cpp(
#include <functional>
#include <iostream>
int sum(int a, int b, int c, int d, int e) {
    return a + b + c + d + e;
}
int main() {
    std::function<int(int, int, int, int, int)> f = nullptr;
    std::cout << (f == nullptr) << !f;
    f = sum;
    std::cout << f(1, 2, 3, 4, 5) << (f != nullptr);
    f = nullptr;
    try {
        f(1, 2, 3, 4, 5);
    } catch (const std::bad_function_call& e) {
        std::cout << " bad";
    }
}
)cpp", "11151 bad"},
    {"APointerSharedBetweenFunctions", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
#include <utility>
#include <vector>
struct Seed {
    int n;
};
int count(std::shared_ptr<Seed> s) {
    return s.use_count();
}
int look(const std::shared_ptr<Seed>& s) {
    return s.use_count();
}
int main() {
    auto s = std::make_shared<Seed>();
    s->n = 5;
    std::cout << count(s) << look(s) << s.use_count() << count(std::move(s)) << (s == nullptr);
    std::vector<std::shared_ptr<Seed>> v;
    v.push_back(std::make_shared<Seed>());
    v.push_back(v[0]);
    std::cout << v[1].use_count();
    v.pop_back();
    std::cout << v[0].use_count();
}
)cpp", "2222121"},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Pointers, Samples, testing::ValuesIn(kSamples), row_name);
