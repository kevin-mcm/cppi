/// @file ComparisonsTest.cpp
/// @brief Tests of comparisons that look like the arguments of a template.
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
    {"ComparisonWithANegativeNumber", Standard::Cpp98, std::nullopt, R"cpp(
int main() {
    double d = 1;
    std::cout << (d < 0.01 && d > -0.01);
    d = 0;
    std::cout << (d < 0.01 && d > -0.01) << '\n';
    return 0;
}
)cpp", "01\n"},
    {"ComparisonOfTheElementsOfALoop", Standard::Cpp98, std::nullopt, R"cpp(
int main() {
    int v[4] = {3, 1, -1, 2};
    int i = 0, n = 4;
    while (i < n && v[i] > -1) {
        std::cout << v[i];
        ++i;
    }
    std::cout << i << '\n';
}
)cpp", "312\n"},
    {"ComparisonWithParentheses", Standard::Cpp98, std::nullopt, R"cpp(
int main() {
    int a = 1, b = 2, c = 9, d = 3;
    if (a < b && c > (d + 1)) std::cout << "yes";
    if (a < b || c > *&d) std::cout << "yes";
    if (a < b and c > +d) std::cout << "yes";
    std::cout << '\n';
}
)cpp", "yesyesyes\n"},
    {"ComparisonOfNamesOfAClass", Standard::Cpp98, std::nullopt, R"cpp(
struct P {
    int x, y;
    bool in() const { return x < 5 && y > -5; }
};
int main() {
    P p = {1, 2};
    std::cout << p.in() << (p.x < 5 && p.y > -5) << '\n';
}
)cpp", "11\n"},
    {"TemplateWithAConditionAsItsArgument", Standard::Cpp98, std::nullopt, R"cpp(
template <bool B>
struct Yes {
    int n;
    Yes(int a) : n(B ? a : -a) {}
};
template <bool B>
int pick(int a) {
    return B ? a : -a;
}
int main() {
    const bool a = true, b = false;
    std::cout << Yes < a && b > (3).n << Yes < a || b > (3).n << pick < a && b > (4) << pick < a || b > (4) << '\n';
}
)cpp", "-33-44\n"},
    {"ComparisonInAMacro", Standard::Cpp98, std::nullopt, R"cpp(
#define IN(x) (x < 5 && x > -5)
int main() {
    int n = 2;
    std::cout << IN(n) << '\n';
}
)cpp", "1\n"},
    {"DeductionWithBracesInAnExpression", Standard::Cpp17, Feature::ClassTemplateDeduction, R"cpp(
#include <vector>
int main() {
    auto p = std::pair{1, 2.5};
    std::cout << p.second << ' ';
    for (int n : std::vector{1, 2, 3}) std::cout << n;
    std::cout << '\n';
}
)cpp", "2.5 123\n"},
};

const Mistake kMistakes[] = {
    {"ComparisonWithANameThatIsNotThere", Standard::Cpp98, R"cpp(
int main() {
    int a = 1;
    return a < 3 && b > -1;
}
)cpp", DiagCode::UnknownIdentifier},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Comparisons, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Comparisons, Mistakes, testing::ValuesIn(kMistakes), row_name);
