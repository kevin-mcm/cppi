/// @file CallablesTest.cpp
/// @brief Tests of calls to what a lambda captured and of pointers to functions as members.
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
    {"LambdaThatCallsAnotherOne", Standard::Cpp11, Feature::Auto, R"cpp(
int main() {
    int x = 2;
    auto f = [x]() { return x; };
    auto g = [&] { return f() + 1; };
    auto h = [=] { return f() + 2; };
    auto k = [&f] { return f(); };
    auto m = [f] { return f(); };
    std::cout << g() << h() << k() << m() << '\n';
}
)cpp", "3422\n"},
    {"LambdaThatCallsAFunctionThatItCaptured", Standard::Cpp11, std::nullopt, R"cpp(
#include <functional>
#include <vector>
int twice(int n) {
    return 2 * n;
}
int main() {
    int (*p)(int) = twice;
    std::function<int(int)> q = twice;
    auto a = [&](int n) { return p(n) + q(n); };
    auto b = [=](int n) { return p(n) + q(n); };
    std::vector<int> v = {1, 2};
    for (int n : v) std::cout << a(n) << b(n);
    std::cout << '\n';
}
)cpp", "4488\n"},
    {"GenericLambdaThatCallsAnotherOne", Standard::Cpp14, std::nullopt, R"cpp(
int main() {
    auto show = [](auto x) { std::cout << x << ' '; };
    auto both = [&](auto a, auto b) {
        show(a);
        show(b);
    };
    both(1, "two");
    std::cout << '\n';
}
)cpp", "1 two \n"},
    {"RecursionThroughAFunction", Standard::Cpp11, Feature::Lambdas, R"cpp(
#include <functional>
int main() {
    std::function<int(int)> fact = [&](int n) { return n < 2 ? 1 : n * fact(n - 1); };
    std::cout << fact(5) << '\n';
}
)cpp", "120\n"},
    {"MemberThatCanBeCalledFromALambda", Standard::Cpp11, std::nullopt, R"cpp(
#include <functional>
struct Button {
    std::function<int(int)> action;
    int base;
    int press(int n) {
        auto go = [this](int k) { return action(k) + base; };
        return go(n);
    }
    int direct(int n) { return action(n); }
};
int main() {
    Button b;
    b.action = [](int n) { return n * 10; };
    b.base = 1;
    std::cout << b.press(2) << b.direct(3) << '\n';
}
)cpp", "2130\n"},
    {"LambdaInsideALambdaThatCallsAnOuterOne", Standard::Cpp11, Feature::Auto, R"cpp(
int main() {
    auto add = [](int a, int b) { return a + b; };
    auto outer = [&](int x) {
        auto inner = [&](int y) { return add(x, y); };
        return inner(1) + inner(2);
    };
    std::cout << outer(10) << '\n';
}
)cpp", "23\n"},
    {"FunctionThatCallsItselfThroughAVariable", Standard::Cpp11, Feature::Lambdas, R"cpp(
#include <functional>
int main() {
    std::function<int(int)> fact = [&](int n) { return n < 2 ? 1 : n * fact(n - 1); };
    std::function<int(int)> fib;
    fib = [&fib](int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); };
    std::cout << fact(5) << ' ' << fib(10) << '\n';
}
)cpp", "120 55\n"},
    {"ListThatPointsToItself", Standard::Cpp98, std::nullopt, R"cpp(
struct Node {
    int value;
    Node* next;
};
int main() {
    Node n = {7, &n};
    std::cout << n.next->next->value << '\n';
}
)cpp", "7\n"},
    {"TheSameNameOutside", Standard::Cpp11, std::nullopt, R"cpp(
#include <string>
int main() {
    std::string name = "Ana";
    {
        std::string other = name + "!";
        std::cout << other;
    }
    std::cout << name << '\n';
}
)cpp", "Ana!Ana\n"},
    {"PointersToFunctionsAsMembers", Standard::Cpp98, std::nullopt, R"cpp(
int add(int a, int b) {
    return a + b;
}
int mul(int a, int b) {
    return a * b;
}
struct Ops {
    int (*f)(int, int);
    int (*table[2])(int, int);
    int n;
    static int (*shared)(int, int);
    int run(int a, int b) { return f(a, b) + table[1](a, b); }
};
int (*Ops::shared)(int, int) = add;
int main() {
    Ops o = {add, {add, mul}, 1};
    std::cout << o.f(1, 2) << o.table[1](3, 4) << Ops::shared(2, 2) << o.run(5, 6) << o.n << '\n';
}
)cpp", "3124411\n"},
    {"PointerToAFunctionWithADefaultValue", Standard::Cpp11, Feature::Nullptr, R"cpp(
void hello() {
    std::cout << "hello";
}
class Button {
    void (*click_)() = nullptr;

public:
    void on(void (*f)()) { click_ = f; }
    void press() {
        if (click_ != nullptr) {
            click_();
        } else {
            std::cout << "-";
        }
    }
};
int main() {
    Button b;
    b.press();
    b.on(hello);
    b.press();
    std::cout << '\n';
}
)cpp", "-hello\n"},
    {"PointerToAFunctionWithoutAValue", Standard::Cpp98, std::nullopt, R"cpp(
int add(int a, int b) {
    return a + b;
}
int (*global)(int, int);
int main() {
    int (*f)(int, int);
    f = add;
    int (*g)(int, int) = add, n = 2;
    std::cout << f(1, 2) << g(3, 4) << n << (global == 0) << '\n';
}
)cpp", "3721\n"},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Callables, Samples, testing::ValuesIn(kSamples), row_name);
