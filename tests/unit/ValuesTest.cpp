/// @file ValuesTest.cpp
/// @brief Tests of std::tuple, std::optional, std::variant and std::expected.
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
    {"TieGivesValuesAndCompares", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <tuple>
#include <utility>
struct Date {
    int year;
    int month;
    int day;
    bool operator<(const Date& o) const { return std::tie(year, month, day) < std::tie(o.year, o.month, o.day); }
    bool operator==(const Date& o) const { return std::tie(year, month, day) == std::tie(o.year, o.month, o.day); }
};
std::tuple<int, std::string, double> crop() {
    return std::make_tuple(3, std::string("corn"), 2.5);
}
std::pair<int, int> two() {
    return std::make_pair(4, 5);
}
int main() {
    int n;
    std::string name;
    double price;
    std::tie(n, name, price) = crop();
    std::cout << n << name << price;
    int a;
    int b;
    std::tie(a, b) = two();
    std::cout << a << b;
    std::tie(a, std::ignore) = two();
    std::tie(a, b) = std::make_tuple(b, a);
    std::cout << a << b;
    Date x = {2026, 12, 31};
    Date y = {2027, 1, 1};
    std::cout << (x < y) << (y < x) << (x == x) << (x == y);
    auto t = std::tie(a, b);
    std::get<0>(t) = 9;
    std::cout << a;
}
)cpp", "3corn2.5455410109"},
    {"TuplesAreOrderedWithOneOperator", Standard::Cpp20, Feature::ThreeWayComparison, R"cpp(
#include <compare>
#include <iostream>
#include <string>
#include <tuple>
struct Date {
    int year;
    int month;
    auto operator<=>(const Date& o) const { return std::tie(year, month) <=> std::tie(o.year, o.month); }
};
int main() {
    auto a = std::make_tuple(1, std::string("b"), 2.5);
    auto b = std::make_tuple(1, std::string("c"), 0.5);
    std::cout << ((a <=> b) < 0) << ((b <=> a) > 0) << ((a <=> a) == 0) << (a < b);
    Date x{2026, 5};
    Date y{2026, 7};
    std::cout << ((x <=> y) < 0) << (x < y) << (x >= y);
}
)cpp", "1111110"},
    {"ApplyCallsWithTheElementsOfATuple", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <tuple>
#include <utility>
int area(int w, int h) {
    return w * h;
}
int main() {
    std::tuple<int, int> size{3, 4};
    std::cout << std::apply(area, size) << std::apply(area, std::make_pair(5, 6))
              << std::apply([](auto... n) { return (n + ...); }, std::make_tuple(1, 2, 3, 4));
    std::apply([](const std::string& s, int n) { std::cout << s << n; }, std::make_tuple("corn", 7));
}
)cpp", "123010corn7"},
    {"AnOptionalIsComparedAndReplaced", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
#include <optional>
#include <string>
std::optional<std::string> find(int n) {
    if (n == 0) return std::nullopt;
    if (n == 1) return "hen";
    return {};
}
int main() {
    auto a = find(1);
    auto b = find(0);
    std::cout << (a == std::nullopt) << (b == std::nullopt) << (a != std::nullopt) << (a == "hen") << (a != "cow")
              << (a == b) << (b < a) << (b == find(2));
    const std::optional<std::string> c = a;
    std::cout << *c << c->size();
    b.emplace(3, 'x');
    std::cout << *b;
    b = std::nullopt;
    std::cout << b.has_value();
    a.swap(b);
    std::cout << a.has_value() << b.value_or("none") << a.value_or("none");
    std::optional<int> n = 5;
    n = 7;
    std::cout << (n == 7) << (n > std::optional<int>(6)) << *std::make_optional(3);
    std::optional<std::unique_ptr<int>> p = std::make_unique<int>(8);
    std::cout << **p;
}
)cpp", "01111011hen3xxx00hennone1138"},
    {"AnOptionalFreesWhatItHolds", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
#include <optional>
struct Hen {
    ~Hen() { std::cout << "~"; }
};
int main() {
    std::optional<std::shared_ptr<Hen>> a = std::make_shared<Hen>();
    std::cout << a.has_value();
    a.reset();
    std::cout << a.has_value() << ".";
}
)cpp", "1~0."},
    {"AVariantInEveryWay", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <utility>
#include <variant>
using Value = std::variant<int, std::string, double>;
template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};
template <class... Ts>
overloaded(Ts...) -> overloaded<Ts...>;
std::string name(const Value& v) {
    return std::visit(
        overloaded{[](int) { return std::string("int"); }, [](const std::string& s) { return "text " + s; },
                   [](double) { return std::string("double"); }},
        v);
}
int main() {
    Value v = 5;
    std::cout << name(v);
    v = "corn";
    std::cout << name(v) << v.index();
    std::visit([](auto& x) { x += x; }, v);
    const Value c = v;
    std::cout << std::get<std::string>(c) << std::holds_alternative<int>(c);
    if (const std::string* s = std::get_if<std::string>(&c)) std::cout << s->size();
    std::cout << (std::get_if<int>(&c) == nullptr) << (c == v) << (c == Value(3));
    v.emplace<double>(2.5);
    std::cout << std::get<double>(v);
    Value w = std::move(v);
    std::cout << w.index();
    std::variant<std::monostate, int> none;
    std::cout << none.index();
    try {
        std::get<int>(none);
    } catch (const std::bad_variant_access&) {
        std::cout << " no int";
    }
}
)cpp", "inttext corn1corncorn081102.520 no int"},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Values, Samples, testing::ValuesIn(kSamples), row_name);
