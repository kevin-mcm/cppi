/// @file ExceptionsTest.cpp
/// @brief Tests of what an exception destroys on its way.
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
    {"ATemporaryThatAReferenceTakes", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
void f(const std::string& s) {
    throw 1;
}
int main() {
    try {
        f("hay");
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"ATemporaryPassedByValue", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
void f(std::string s) {
    throw 1;
}
int main() {
    try {
        f("hay");
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"AMemberAlreadyBuilt", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
struct A {
    std::string s;
    A() : s("x") { throw 1; }
};
int main() {
    try {
        A a;
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"TheNextMemberThrows", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
struct T {
    T() { throw 1; }
};
struct A {
    std::string s;
    T t;
    A() : s("x") {}
};
int main() {
    try {
        A a;
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"ABaseAlreadyBuilt", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
struct B {
    std::string s;
    B() : s("x") {}
};
struct A : B {
    A() { throw 1; }
};
int main() {
    try {
        A a;
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"NewOfAnObjectThatThrows", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
struct A {
    A() { throw 1; }
};
int main() {
    try {
        A* a = new A();
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"NewWithArguments", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
struct A {
    A(int n) {
        if (n > 1) throw 1;
    }
};
int main() {
    try {
        A* a = new A(2);
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"TwoTemporaries", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
struct A {
    std::string s;
    A(const char* t) : s(t) {}
};
int g() {
    throw 1;
}
void f(const A& a, int b) {}
int main() {
    try {
        f(A("x"), g());
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"AnElementOfAVector", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
struct A {
    std::string s;
    A(int n) : s("x") {
        if (n == 3) throw 1;
    }
};
int main() {
    try {
        std::vector<A> v;
        v.push_back(A(1));
        v.push_back(A(3));
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"ALocalThatWasGoingToBeReturned", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
std::string f() {
    std::string s = "a";
    throw 1;
    return s;
}
int main() {
    try {
        f();
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"ATemporaryInACondition", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
bool f(const std::string& s) {
    throw 1;
}
int main() {
    try {
        if (f("hay")) std::cout << 2;
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "1"},
    {"ATemporaryInTheConditionOfALoop", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
bool f(const std::string& s) {
    static int n = 0;
    n++;
    if (n == 3) throw 1;
    return true;
}
int main() {
    try {
        while (f("hay")) std::cout << 2;
    } catch (int n) {
        std::cout << 1;
    }
}
)cpp", "221"},
    {"EverythingBuiltIsDestroyedInOrder", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
struct Part {
    int n;
    Part(int x) : n(x) {
        if (x == 9) throw x;
        std::cout << x;
    }
    ~Part() { std::cout << '~' << n; }
};
struct Base {
    Part first;
    Base() : first(1) {}
    ~Base() { std::cout << "~B"; }
};
struct Barn : Base {
    Part second;
    Part third;
    Part bad;
    Barn(int n) : second(2), third(3), bad(n) {}
    ~Barn() { std::cout << "~b"; }
};
int main() {
    try {
        Barn a(4);
        std::cout << ' ';
        Barn b(9);
    } catch (int n) {
        std::cout << " caught " << n;
    }
}
)cpp", "1234 123~3~2~B~1~b~4~3~2~B~1 caught 9"},
    {"TheBodyOfAConstructorThrows", Standard::Cpp11, Feature::DelegatingConstructors, R"cpp(
#include <iostream>
struct Part {
    int n;
    Part(int x) : n(x) { std::cout << x; }
    ~Part() { std::cout << '~' << n; }
};
struct Barn {
    Part a;
    Part b;
    Barn() : Barn(1) { throw 7; }
    Barn(int n) : a(n), b(n + 1) {
        if (n == 5) throw 8;
    }
    ~Barn() { std::cout << "~b"; }
};
int main() {
    try {
        Barn x;
    } catch (int n) {
        std::cout << " caught " << n << ' ';
    }
    try {
        Barn x(5);
    } catch (int n) {
        std::cout << " caught " << n;
    }
}
)cpp", "12~b~2~1 caught 7 56~6~5 caught 8"},
    {"ATemporaryInsideAnExpressionThatThrowsTwice", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
struct Part {
    int n;
    Part(int x) : n(x) { std::cout << x; }
    ~Part() { std::cout << '~' << n; }
    int value() const { return n; }
};
int risky(const Part& p) {
    if (p.n > 1) throw p.n;
    return p.n;
}
int main() {
    for (int i = 1; i < 4; ++i) {
        try {
            int got = Part(i).value() + risky(Part(i));
            std::cout << '=' << got << ' ';
        } catch (int n) {
            std::cout << "!" << n << ' ';
        }
    }
}
)cpp", "11~1~1=2 22~2~2!2 33~3~3!3 "},
    {"AnExceptionInsideACatchAndThroughFunctions", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
struct Part {
    int n;
    Part(int x) : n(x) {}
    ~Part() { std::cout << '~' << n; }
};
void inner() {
    Part p(1);
    throw 5;
}
void middle() {
    Part p(2);
    try {
        Part q(3);
        inner();
    } catch (int) {
        Part r(4);
        throw;
    }
}
int main() {
    try {
        middle();
    } catch (int n) {
        std::cout << n;
    }
}
)cpp", "~1~3~4~25"},
    {"OnlyWhatWasBuiltInAPartThatRunsSometimes", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
struct Part {
    int n;
    Part(int x) : n(x) { std::cout << x; }
    ~Part() { std::cout << '~' << n; }
    operator bool() const { return n > 1; }
};
int fail(const Part&) {
    throw 0;
}
int main() {
    for (int i = 1; i < 3; ++i) {
        try {
            if (Part(i) && fail(Part(5))) std::cout << "never";
            std::cout << "no ";
        } catch (int) {
            std::cout << "! ";
        }
        try {
            int x = i == 1 ? 7 : fail(Part(6));
            std::cout << x << ' ';
        } catch (int) {
            std::cout << "! ";
        }
    }
}
)cpp", "1~1no 7 25~5~2! 6~6! "},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Exceptions, Samples, testing::ValuesIn(kSamples), row_name);
