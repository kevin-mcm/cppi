/// @file VectorsTest.cpp
/// @brief Tests of std::vector.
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
    {"AVectorOfARangeOrOfItself", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
#include <string>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x;
    std::cout << ' ';
}
int main() {
    int raw[] = {1, 2, 3, 4};
    std::vector<int> a(raw, raw + 4), b(a.begin() + 1, a.end()), c(3, 5), d{3, 5};
    show(a);
    show(b);
    show(c);
    show(d);
    a.assign(b.begin(), b.end());
    show(a);
    a.assign(2, 9);
    show(a);
    a.assign({7, 8});
    show(a);
    std::string s = "ok";
    std::vector<char> letters(s.begin(), s.end());
    show(letters);
    std::vector<long> longs(b.begin(), b.end());
    show(longs);
}
)cpp", "1234 234 555 35 234 99 78 ok 234 "},
    {"InsertInAnyPlace", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <iostream>
#include <vector>
void show(const std::vector<int>& v) {
    for (int x : v) std::cout << x;
    std::cout << ' ';
}
int main() {
    std::vector<int> v{1, 5};
    auto it = v.insert(v.begin() + 1, 2);
    std::cout << *it;
    v.insert(v.begin() + 2, 2, 3);
    show(v);
    std::vector<int> w{7, 8, 9};
    it = v.insert(v.end(), w.begin(), w.end());
    show(v);
    std::cout << *it << ' ';
    it = v.insert(v.begin(), {4, 4});
    show(v);
    std::cout << it - v.begin();
    v.insert(v.begin() + 1, v[3]);
    show(v);
    it = v.insert(v.begin(), 0, 6);
    std::cout << *it;
}
)cpp", "212335 12335789 7 4412335789 042412335789 4"},
    {"EraseOneOrSeveral", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <iostream>
#include <vector>
void show(const std::vector<int>& v) {
    for (int x : v) std::cout << x;
    std::cout << ' ';
}
int main() {
    std::vector<int> v{0, 1, 2, 3, 4, 5, 6};
    auto it = v.erase(v.begin() + 1);
    std::cout << *it << ' ';
    show(v);
    it = v.erase(v.begin() + 1, v.begin() + 3);
    std::cout << *it << ' ';
    show(v);
    it = v.erase(v.end() - 1);
    std::cout << (it == v.end()) << ' ';
    show(v);
    it = v.erase(v.begin(), v.begin());
    std::cout << *it << ' ';
    for (auto i = v.begin(); i != v.end();) {
        if (*i % 2 == 0)
            i = v.erase(i);
        else
            ++i;
    }
    show(v);
    v.erase(v.begin(), v.end());
    std::cout << v.empty();
}
)cpp", "2 023456 4 0456 1 045 0 5 1"},
    {"ComparingVectors", Standard::Cpp98, std::nullopt, R"cpp(
#include <iostream>
#include <vector>
int main() {
    std::vector<int> a(2, 1), b(3, 1), c(2, 2);
    std::cout << (a == b) << (a != b) << (a < b) << (b < c) << (c > a) << (a <= a) << (c >= b)
              << (a == std::vector<int>(2, 1));
}
)cpp", "01111111"},
    {"DataCapacityAndSwap", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
#include <utility>
#include <vector>
int sum(const int* p, int n) {
    int s = 0;
    for (int i = 0; i < n; ++i) s += p[i];
    return s;
}
int main() {
    std::vector<int> v;
    v.reserve(10);
    std::cout << v.capacity() << v.size() << ' ';
    v = {1, 2, 3};
    std::cout << sum(v.data(), v.size()) << ' ';
    v.data()[0] = 5;
    std::vector<int> w{9};
    v.swap(w);
    std::cout << v[0] << w[0] << ' ';
    swap(v, w);
    std::cout << v[0] << w[0] << ' ';
    v.shrink_to_fit();
    std::cout << v.capacity() << ' ' << (v.cend() - v.cbegin()) << *v.crbegin();
}
)cpp", "100 6 95 59 3 33"},
    {"EmplaceBuildsInPlaceWithAnyNumberOfValues", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <vector>
struct Row {
    int a, b, c, d, e, f, g;
    Row(int a, int b, int c, int d, int e, int f, int g) : a(a), b(b), c(c), d(d), e(e), f(f), g(g) {}
};
struct P {
    std::string name;
    int n;
    P(std::string s, int n) : name(std::move(s)), n(n) { std::cout << '+'; }
    P(const P& o) : name(o.name), n(o.n) { std::cout << 'c'; }
    P(P&& o) noexcept : name(std::move(o.name)), n(o.n) { std::cout << 'm'; }
    P& operator=(P&& o) {
        name = std::move(o.name);
        n = o.n;
        return *this;
    }
};
int main() {
    std::vector<Row> rows;
    rows.emplace_back(1, 2, 3, 4, 5, 6, 7);
    std::cout << rows[0].g;
    std::vector<P> v;
    v.reserve(4);
    v.emplace_back("hay", 1);
    v.emplace(v.begin(), "corn", 2);
    std::cout << v[0].name << v[1].name << v[1].n;
}
)cpp", "7++mcornhay1"},
    {"AVectorOfVectorsAndOfWhatOnlyMoves", Standard::Cpp14, std::nullopt, R"cpp(
#include <iostream>
#include <memory>
#include <vector>
int main() {
    std::vector<std::vector<int>> grid(2, std::vector<int>(3, 1));
    grid[1][2] = 7;
    grid.push_back({4, 5});
    int s = 0;
    for (const auto& row : grid)
        for (int x : row) s += x;
    std::cout << s << ' ';
    std::vector<std::unique_ptr<int>> v;
    v.push_back(std::make_unique<int>(3));
    v.emplace_back(new int(4));
    v.insert(v.begin(), std::make_unique<int>(2));
    v.erase(v.begin() + 1);
    std::cout << *v[0] << *v[1] << v.size();
    std::vector<std::unique_ptr<int>> w = std::move(v);
    std::cout << v.size() << w.size();
}
)cpp", "21 24202"},
    {"VectorOfBoolAndOfPairs", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <utility>
#include <vector>
int main() {
    std::vector<bool> on(3);
    on[1] = true;
    std::cout << on[0] << on[1] << on[2] << ' ';
    std::vector<std::pair<int, char>> v;
    v.push_back({1, 'a'});
    v.emplace_back(2, 'b');
    v.push_back(std::make_pair(3, 'c'));
    for (auto& p : v) std::cout << p.first << p.second;
    for (const auto& p : v) std::cout << p.second;
}
)cpp", "010 1a2b3cabc"},
    {"EraseAndEraseIfForAVector", Standard::Cpp20, std::nullopt, R"cpp(
#include <iostream>
#include <vector>
int main() {
    std::vector<int> v{1, 2, 3, 2, 4, 2};
    std::cout << std::erase(v, 2) << v.size() << std::erase_if(v, [](int x) { return x > 2; }) << v.size();
}
)cpp", "3321"},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Vectors, Samples, testing::ValuesIn(kSamples), row_name);
