/// @file MathematicsTest.cpp
/// @brief Tests of the functions of C and of std::numeric_limits.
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
    {"Mathematics", Standard::Cpp11, std::nullopt, R"cpp(
#include <cmath>
#include <iostream>
int main() {
    std::cout << std::sqrt(2.0) << ' ' << std::sqrt(16) << ' ' << std::pow(2, 10) << ' ' << std::pow(2.5, -1) << ' '
              << std::abs(-3) << std::abs(-2.5) << std::abs(-7L) << std::fabs(-1) << ' ' << std::floor(-2.5)
              << std::ceil(-2.5) << std::round(-2.5) << std::trunc(-2.7) << ' ' << std::round(2.4) << std::lround(2.5)
              << ' ' << std::fmod(7.5, 2) << std::hypot(3, 4) << std::cbrt(27.0) << ' ';
    std::cout << std::sin(1.0) << ' ' << std::cos(0.0) << ' ' << std::tan(0.5) << ' ' << std::atan2(1.0, -1.0) << ' '
              << std::acos(-1.0) << ' ' << std::exp(1.0) << ' ' << std::log(10.0) << ' ' << std::log10(1000.0)
              << std::log2(8.0) << ' ' << std::sinh(1.0) << ' ';
    std::cout << std::isnan(std::sqrt(-1.0)) << std::isinf(1e308 * 10) << std::isfinite(2.0) << std::signbit(-0.0)
              << std::copysign(3.0, -1.0) << std::fmin(1, 2.5) << std::fmax(1, 2.5) << std::fdim(5, 3)
              << std::fma(2, 3, 4) << ' ';
    double whole;
    std::cout << std::modf(3.25, &whole) << whole << std::ldexp(3.0, 2) << std::remainder(7.0, 4.0) << std::exp2(3.0)
              << std::expm1(0.0) << std::erf(0.0);
}
)cpp", "1.41421 4 1024 0.4 32.571 -3-2-3-2 23 1.553 0.841471 1 0.546302 2.35619 3.14159 2.71828 2.30259 33 1.1752 1111-312.5210 0.25312-1800"},
    {"MathematicsWithoutStd", Standard::Cpp98, std::nullopt, R"cpp(
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
double half(double x) {
    return x / 2;
}
int main() {
    std::cout << sqrt(9.0) << abs(-4) << pow(3.0, 2) << fabs(-1.5) << floor(2.7) << ' ' << (isdigit('7') != 0)
              << (char)toupper('x') << strlen("four") << half(sqrt(4.0)) << ' ';
    double (*f)(double) = sqrt;
    std::cout << f(25.0) << ::abs(-1) << atoi(" -42x");
}
)cpp", "3491.52 1X41 51-42"},
    {"AProgramSOwnFunctionsWin", Standard::Cpp17, std::nullopt, R"cpp(
#include <cmath>
#include <iostream>
int round(int x) {
    return x / 10 * 10;
}
struct Cow {
    int floor;
    int abs(int x) { return x + floor; }
    int both() { return abs(1); }
};
double log(const char* text) {
    return 7;
}
int main() {
    Cow c{2};
    std::cout << round(27) << c.floor << c.abs(3) << c.both() << log("x");
    int pow = 5;
    std::cout << pow;
}
)cpp", "2025375"},
    {"Letters", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <algorithm>
#include <cctype>
#include <iostream>
#include <string>
int main() {
    std::string s = "Hen House 7!\t";
    int letters = 0, digits = 0, spaces = 0, marks = 0, upper = 0;
    for (unsigned char c : s) {
        if (std::isalpha(c)) ++letters;
        if (std::isdigit(c)) ++digits;
        if (std::isspace(c)) ++spaces;
        if (std::ispunct(c)) ++marks;
        if (std::isupper(c)) ++upper;
    }
    std::cout << letters << digits << spaces << marks << upper << ' ';
    std::transform(s.begin(), s.end(), s.begin(), ::toupper);
    std::cout << s.substr(0, 9) << ' ';
    for (char& c : s) c = std::tolower(c);
    std::cout << s.substr(0, 9) << ' ' << !!std::isalnum('_') << !!std::isxdigit('f') << !!std::isblank(' ')
              << !!std::iscntrl('\n') << !!std::isprint('a') << !!std::isgraph(' ') << !!std::islower('a')
              << std::count_if(s.begin(), s.end(), [](unsigned char c) { return std::isalpha(c); });
}
)cpp", "81312 HEN HOUSE hen house 01111018"},
    {"TextsOfC", Standard::Cpp98, std::nullopt, R"cpp(
#include <cstring>
#include <iostream>
int main() {
    char name[20] = "hen";
    std::cout << std::strlen(name) << sizeof(name) << std::strcmp(name, "hen") << (std::strcmp(name, "hex") < 0)
              << (std::strcmp("b", "a") > 0) << ' ';
    std::strcat(name, "house");
    std::cout << name << ' ';
    char other[20];
    std::strcpy(other, name);
    other[0] = 'd';
    std::cout << other << std::strlen(other) << ' ' << std::strchr(other, 'h') << (std::strchr(other, 'z') == 0) << ' '
              << std::strstr(other, "us") << std::strncmp("hens", "hen", 3);
    char few[5];
    std::strncpy(few, "goats", 4);
    few[4] = '\0';
    std::cout << few;
}
)cpp", "320011 henhouse denhouse8 house1 use0goat"},
    {"TheLimitsOfEachType", Standard::Cpp11, Feature::Constexpr, R"cpp(
#include <iostream>
#include <limits>
template <class T>
T lowest_of(const T* p, int n) {
    T best = std::numeric_limits<T>::max();
    for (int i = 0; i < n; ++i)
        if (p[i] < best) best = p[i];
    return best;
}
int main() {
    std::cout << std::numeric_limits<int>::max() << ' ' << std::numeric_limits<int>::min() << ' '
              << std::numeric_limits<long long>::max() << ' ' << std::numeric_limits<unsigned>::max() << ' '
              << std::numeric_limits<unsigned long>::max() << ' ' << std::numeric_limits<short>::min() << ' '
              << int(std::numeric_limits<char>::max()) << int(std::numeric_limits<unsigned char>::max())
              << std::numeric_limits<bool>::max() << ' ' << std::numeric_limits<unsigned>::min() << ' ';
    std::cout << std::numeric_limits<double>::max() << ' ' << std::numeric_limits<double>::min() << ' '
              << std::numeric_limits<double>::lowest() << ' ' << std::numeric_limits<double>::epsilon() << ' '
              << std::numeric_limits<double>::infinity() << ' ' << std::numeric_limits<int>::digits
              << std::numeric_limits<int>::digits10 << std::numeric_limits<long>::digits
              << std::numeric_limits<double>::digits10 << std::numeric_limits<int>::is_signed
              << std::numeric_limits<unsigned>::is_signed << std::numeric_limits<double>::is_integer << ' ';
    int a[] = {5, 2, 9};
    double b[] = {1.5, 0.5};
    std::cout << lowest_of(a, 3) << lowest_of(b, 2);
    constexpr int kMax = std::numeric_limits<int>::max();
    static_assert(kMax > 5, "x");
    static_assert(std::numeric_limits<int>::lowest() < 0, "y");
}
)cpp", "2147483647 -2147483648 9223372036854775807 4294967295 18446744073709551615 -32768 1272551 0 1.79769e+308 2.22507e-308 -1.79769e+308 2.22045e-16 inf 3196315100 20.5"},
    {"TheNumbersOfMathematics", Standard::Cpp20, std::nullopt, R"cpp(
#include <iostream>
#include <numbers>
using namespace std::numbers;
int main() {
    std::cout << std::numbers::pi << ' ' << e << ' ' << sqrt2 << ' ' << pi_v<double> / 2 << ' ' << phi << ' ' << ln2
              << ' ' << std::numbers::inv_pi;
    constexpr double area = pi * 4;
    std::cout << ' ' << area;
}
)cpp", "3.14159 2.71828 1.41421 1.5708 1.61803 0.693147 0.31831 12.5664"},
    {"KeysThatArePointers", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
struct Node {
    int id;
    Node* next = nullptr;
};
int main() {
    Node a{1}, b{2}, c{3};
    a.next = &b;
    b.next = &c;
    c.next = &a;
    std::unordered_set<Node*> seen;
    Node* at = &a;
    while (seen.insert(at).second) at = at->next;
    std::cout << seen.size() << at->id;
    std::unordered_map<const Node*, int> far{{&a, 0}, {&b, 5}};
    std::cout << far[&b] << far.count(&c);
    std::set<Node*> s{&a, &b, &a};
    std::map<Node*, int> m;
    ++m[&a];
    ++m[&a];
    std::cout << s.size() << m[&a];
}
)cpp", "315022"},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Mathematics, Samples, testing::ValuesIn(kSamples), row_name);
