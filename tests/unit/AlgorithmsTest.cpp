/// @file AlgorithmsTest.cpp
/// @brief Tests of <algorithm>, <numeric>, <iterator> and the operators of <functional>.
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
    {"LookForThingsInARange", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>
bool even(int n) {
    return n % 2 == 0;
}
int main() {
    std::vector<int> v{3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5};
    const std::vector<int> c = v;
    std::cout << (std::find(v.begin(), v.end(), 4) - v.begin()) << (std::find(c.begin(), c.end(), 7) == c.end()) << ' ';
    std::cout << (std::find_if(v.begin(), v.end(), even) - v.begin())
              << (std::find_if_not(v.begin(), v.end(), [](int n) { return n > 2; }) - v.begin()) << ' ';
    std::cout << std::count(v.begin(), v.end(), 5) << std::count_if(c.cbegin(), c.cend(), even) << ' ';
    std::cout << std::all_of(v.begin(), v.end(), [](int n) { return n > 0; })
              << std::any_of(v.begin(), v.end(), [](int n) { return n > 9; }) << std::none_of(v.begin(), v.end(), even)
              << ' ';
    int part[] = {5, 9, 2};
    std::cout << (std::search(v.begin(), v.end(), part, part + 3) - v.begin())
              << (std::search(v.begin(), v.end(), part + 1, part + 1) - v.begin()) << ' ';
    std::vector<int> twins{1, 2, 2, 3};
    std::cout << (std::adjacent_find(twins.begin(), twins.end()) - twins.begin())
              << (std::adjacent_find(v.begin(), v.end()) == v.end()) << ' ';
    std::cout << (std::max_element(v.begin(), v.end()) - v.begin())
              << (std::min_element(v.begin(), v.end()) - v.begin()) << ' ';
    auto both = std::minmax_element(v.begin(), v.end());
    std::cout << (both.first - v.begin()) << (both.second - v.begin()) << ' ';
    std::vector<std::string> words{"pear", "fig", "apple"};
    std::cout << *std::max_element(words.begin(), words.end(),
                                   [](const std::string& a, const std::string& b) { return a.size() < b.size(); });
    std::cout << (std::find(words.begin(), words.end(), "fig") - words.begin());
    std::cout << (std::find_first_of(v.begin(), v.end(), part, part + 3) - v.begin())
              << (std::find_end(v.begin(), v.end(), part, part + 1) - v.begin());
}
)cpp", "21 21 33 100 40 11 51 15 apple1410"},
    {"CompareTwoRanges", Standard::Cpp14, std::nullopt, R"cpp(
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>
int main() {
    std::vector<int> a{1, 2, 3}, b{1, 2, 4}, c{1, 2};
    std::cout << std::equal(a.begin(), a.end(), b.begin()) << std::equal(c.begin(), c.end(), b.begin())
              << std::equal(a.begin(), a.end(), c.begin(), c.end()) << ' ';
    std::cout << std::equal(a.begin(), a.end(), b.begin(), [](int x, int y) { return y - x < 2; }) << ' ';
    auto m = std::mismatch(a.begin(), a.end(), b.begin());
    std::cout << *m.first << *m.second << ' ';
    std::cout << std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end())
              << std::lexicographical_compare(a.begin(), a.end(), c.begin(), c.end()) << ' ';
    std::vector<int> p{3, 1, 2};
    std::cout << std::is_permutation(a.begin(), a.end(), p.begin())
              << std::is_permutation(a.begin(), a.end(), b.begin());
}
)cpp", "010 1 34 10 10"},
    {"CopyTransformAndFill", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <algorithm>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
int main() {
    std::vector<int> v{1, 2, 3, 4, 5};
    std::vector<int> out(5), odd, twice, sums;
    auto end = std::copy(v.begin(), v.end(), out.begin());
    std::cout << (end == out.end()) << ' ';
    show(out);
    std::copy_if(v.begin(), v.end(), std::back_inserter(odd), [](int n) { return n % 2 != 0; });
    show(odd);
    std::transform(v.begin(), v.end(), std::back_inserter(twice), [](int n) { return n * 2; });
    show(twice);
    std::transform(v.begin(), v.end(), twice.begin(), std::back_inserter(sums), [](int a, int b) { return a + b; });
    show(sums);
    std::transform(v.begin(), v.end(), v.begin(), [](int n) { return -n; });
    show(v);
    std::copy_n(v.begin(), 2, out.begin());
    show(out);
    std::copy_backward(out.begin(), out.begin() + 3, out.end());
    show(out);
    std::fill(out.begin(), out.end(), 7);
    std::fill_n(out.begin(), 2, 1);
    show(out);
    int next = 0;
    std::generate(out.begin(), out.end(), [&next] { return next += 3; });
    std::generate_n(out.begin(), 1, [] { return 9; });
    show(out);
    std::vector<std::string> words{"ab", "cd"};
    std::vector<std::string> moved(2);
    std::move(words.begin(), words.end(), moved.begin());
    show(moved);
    std::cout << words[0].size() << ' ';
    std::string text = "Hay";
    std::string upper;
    std::transform(text.begin(), text.end(), std::back_inserter(upper),
                   [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; });
    std::cout << upper << ' ';
    std::copy(odd.begin(), odd.end(), std::ostream_iterator<int>(std::cout, ","));
    std::swap_ranges(out.begin(), out.begin() + 2, out.begin() + 3);
    show(out);
    std::iter_swap(out.begin(), out.begin() + 1);
    show(out);
}
)cpp", "1 1 2 3 4 5 | 1 3 5 | 2 4 6 8 10 | 3 6 9 12 15 | -1 -2 -3 -4 -5 | -1 -2 3 4 5 | -1 -2 -1 -2 3 | 1 1 7 7 7 | 9 6 9 12 15 | ab cd | 0 HAY 1,3,5,12 15 9 9 6 | 15 12 9 9 6 | "},
    {"RemoveReplaceAndUnique", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
int main() {
    std::vector<int> v{1, 2, 3, 2, 5, 2, 7};
    auto end = std::remove(v.begin(), v.end(), 2);
    std::cout << (end - v.begin()) << ' ';
    v.erase(end, v.end());
    show(v);
    v.erase(std::remove_if(v.begin(), v.end(), [](int n) { return n > 4; }), v.end());
    show(v);
    std::vector<int> t{1, 1, 2, 2, 2, 3, 1, 1};
    t.erase(std::unique(t.begin(), t.end()), t.end());
    show(t);
    std::replace(t.begin(), t.end(), 1, 9);
    show(t);
    std::replace_if(t.begin(), t.end(), [](int n) { return n < 5; }, 0);
    show(t);
    std::string s = "a  b   c";
    s.erase(std::unique(s.begin(), s.end(), [](char a, char b) { return a == ' ' && b == ' '; }), s.end());
    std::cout << s << ' ';
    s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
    std::cout << s << ' ';
    std::vector<int> r{1, 2, 3, 4, 5};
    std::reverse(r.begin(), r.end());
    show(r);
    auto where = std::rotate(r.begin(), r.begin() + 2, r.end());
    show(r);
    std::cout << *where << ' ';
    std::vector<int> back(5);
    std::reverse_copy(r.begin(), r.end(), back.begin());
    show(back);
    std::vector<int> kept;
    std::remove_copy_if(r.begin(), r.end(), std::back_inserter(kept), [](int n) { return n == 3; });
    show(kept);
}
)cpp", "4 1 3 5 7 | 1 3 | 1 2 3 1 | 9 2 3 9 | 9 0 0 9 | a b c abc 5 4 3 2 1 | 3 2 1 5 4 | 5 4 5 1 2 3 | 2 1 5 4 | "},
    {"PutInOrder", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <algorithm>
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
struct Cow {
    std::string name;
    int age;
};
int main() {
    std::vector<int> v;
    for (int i = 0; i < 30; ++i) v.push_back(i * 17 % 31);
    std::sort(v.begin(), v.end());
    show(v);
    std::cout << std::is_sorted(v.begin(), v.end()) << ' ';
    std::sort(v.begin(), v.end(), std::greater<int>());
    show(v);
    std::cout << std::is_sorted(v.begin(), v.end()) << ' ';
    std::sort(v.begin(), v.begin() + 4);
    std::cout << v[0] << v[3] << ' ';
    std::vector<Cow> cows;
    for (int i = 0; i < 20; ++i) cows.push_back(Cow{"c" + std::to_string(i), i % 3});
    std::stable_sort(cows.begin(), cows.end(), [](const Cow& a, const Cow& b) { return a.age < b.age; });
    for (const Cow& c : cows) std::cout << c.name << ' ';
    std::vector<int> p{5, 3, 9, 1, 7};
    std::partial_sort(p.begin(), p.begin() + 2, p.end());
    std::cout << "| " << p[0] << p[1] << ' ';
    std::vector<int> n{5, 3, 9, 1, 7};
    std::nth_element(n.begin(), n.begin() + 2, n.end());
    std::cout << n[2] << ' ';
    std::cout << (std::is_sorted_until(p.begin(), p.end()) - p.begin() >= 2) << ' ';
    std::vector<std::pair<int, std::string>> pairs{{2, "b"}, {1, "z"}, {2, "a"}};
    std::sort(pairs.begin(), pairs.end());
    for (const auto& x : pairs) std::cout << x.first << x.second << ' ';
    int raw[] = {3, 2, 1};
    std::sort(raw, raw + 3);
    std::cout << raw[0] << raw[2];
    std::vector<int> none;
    std::sort(none.begin(), none.end());
    std::cout << none.size();
}
)cpp", "0 1 2 3 4 5 6 7 8 9 10 11 12 13 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 | 1 30 29 28 27 26 25 24 23 22 21 20 19 18 17 16 15 13 12 11 10 9 8 7 6 5 4 3 2 1 0 | 0 2730 c0 c3 c6 c9 c12 c15 c18 c1 c4 c7 c10 c13 c16 c19 c2 c5 c8 c11 c14 c17 | 13 5 1 1z 2a 2b 130"},
    {"SearchInWhatIsInOrder", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <algorithm>
#include <iostream>
#include <iterator>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
int main() {
    std::vector<int> v{1, 3, 3, 5, 7, 9};
    std::cout << (std::lower_bound(v.begin(), v.end(), 3) - v.begin())
              << (std::upper_bound(v.begin(), v.end(), 3) - v.begin())
              << (std::lower_bound(v.begin(), v.end(), 4) - v.begin())
              << (std::lower_bound(v.begin(), v.end(), 99) - v.begin()) << ' ';
    std::cout << std::binary_search(v.begin(), v.end(), 5) << std::binary_search(v.begin(), v.end(), 6) << ' ';
    auto r = std::equal_range(v.begin(), v.end(), 3);
    std::cout << (r.second - r.first) << ' ';
    std::vector<int> down{9, 5, 1};
    std::cout << (std::lower_bound(down.begin(), down.end(), 5, [](int a, int b) { return a > b; }) - down.begin())
              << ' ';
    std::vector<int> w{2, 3, 7, 8}, out;
    std::merge(v.begin(), v.end(), w.begin(), w.end(), std::back_inserter(out));
    show(out);
    out.clear();
    std::set_union(v.begin(), v.end(), w.begin(), w.end(), std::back_inserter(out));
    show(out);
    out.clear();
    std::set_intersection(v.begin(), v.end(), w.begin(), w.end(), std::back_inserter(out));
    show(out);
    out.clear();
    std::set_difference(v.begin(), v.end(), w.begin(), w.end(), std::back_inserter(out));
    show(out);
    out.clear();
    std::set_symmetric_difference(v.begin(), v.end(), w.begin(), w.end(), std::back_inserter(out));
    show(out);
    std::vector<int> few{3, 7};
    std::cout << std::includes(v.begin(), v.end(), few.begin(), few.end())
              << std::includes(v.begin(), v.end(), w.begin(), w.end()) << ' ';
    std::vector<int> halves{2, 4, 6, 1, 3, 5};
    std::inplace_merge(halves.begin(), halves.begin() + 3, halves.end());
    show(halves);
}
)cpp", "1336 10 2 1 1 2 3 3 3 5 7 7 8 9 | 1 2 3 3 5 7 8 9 | 3 7 | 1 3 5 9 | 1 2 3 5 8 9 | 10 1 2 3 4 5 6 | "},
    {"DividePermuteAndMakeAHeap", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
bool small(int n) {
    return n < 4;
}
int main() {
    std::vector<int> v{5, 1, 4, 2, 6, 3};
    auto mid = std::stable_partition(v.begin(), v.end(), small);
    show(v);
    std::cout << (mid - v.begin()) << std::is_partitioned(v.begin(), v.end(), small) << ' ';
    std::cout << (std::partition_point(v.begin(), v.end(), small) - v.begin()) << ' ';
    std::vector<int> w{5, 1, 4, 2};
    auto half = std::partition(w.begin(), w.end(), small);
    std::cout << (half - w.begin()) << (w[0] < 4 && w[1] < 4 && w[2] > 3) << ' ';
    std::string s = "abc";
    int n = 0;
    do {
        std::cout << s << ' ';
        ++n;
    } while (std::next_permutation(s.begin(), s.end()));
    std::cout << n << s << std::prev_permutation(s.begin(), s.end()) << s << ' ';
    std::vector<int> h{3, 1, 4, 1, 5, 9};
    std::make_heap(h.begin(), h.end());
    std::cout << h.front() << std::is_heap(h.begin(), h.end()) << ' ';
    h.push_back(7);
    std::push_heap(h.begin(), h.end());
    std::pop_heap(h.begin(), h.end());
    std::cout << h.back() << h.front() << ' ';
    h.pop_back();
    std::sort_heap(h.begin(), h.end());
    show(h);
    int total = 0;
    std::for_each(h.begin(), h.end(), [&total](int x) { total += x; });
    std::cout << total << ' ';
    std::for_each(h.begin(), h.end(), [](int& x) { x *= 10; });
    show(h);
}
)cpp", "1 2 3 5 4 6 | 31 3 21 abc acb bac bca cab cba 6abc0cba 91 97 1 1 3 4 5 7 | 21 10 10 30 40 50 70 | "},
    {"TheSmallestAndTheLargest", Standard::Cpp17, std::nullopt, R"cpp(
#include <algorithm>
#include <iostream>
#include <string>
int main() {
    std::cout << std::min({4, 2, 8}) << std::max({4, 2, 8}) << std::max({1.5, 0.5}) << ' '
              << std::min(3, 5, [](int a, int b) { return a > b; }) << ' ';
    auto p = std::minmax(7, 2);
    std::cout << p.first << p.second << ' ';
    auto q = std::minmax({7, 2, 9});
    std::cout << q.first << q.second << ' ';
    std::cout << std::clamp(15, 0, 10) << std::clamp(-5, 0, 10) << std::clamp(5, 0, 10) << ' ';
    std::string a = "fig", b = "apple";
    std::cout << std::min(a, b) << std::max(a, b)
              << std::max(a, b, [](const std::string& x, const std::string& y) { return x.size() < y.size(); });
}
)cpp", "281.5 5 27 29 1005 applefigapple"},
    {"NumbersOfARange", Standard::Cpp17, std::nullopt, R"cpp(
#include <functional>
#include <iostream>
#include <iterator>
#include <numeric>
#include <string>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
int main() {
    std::vector<int> v{1, 2, 3, 4};
    std::cout << std::accumulate(v.begin(), v.end(), 0) << ' '
              << std::accumulate(v.begin(), v.end(), 1, [](int a, int b) { return a * b; }) << ' '
              << std::accumulate(v.begin(), v.end(), 0.5) << ' ';
    std::cout << std::accumulate(v.begin(), v.end(), std::string("n"), [](std::string s, int n) {
        return s + std::to_string(n);
    }) << ' ';
    std::cout << std::accumulate(v.begin(), v.end(), 1, std::multiplies<int>()) << ' '
              << std::reduce(v.begin(), v.end()) << std::reduce(v.begin(), v.end(), 5) << ' ';
    std::vector<int> w{2, 2, 2, 2};
    std::cout << std::inner_product(v.begin(), v.end(), w.begin(), 0) << ' '
              << std::transform_reduce(v.begin(), v.end(), w.begin(), 1) << ' ';
    std::vector<int> out;
    std::partial_sum(v.begin(), v.end(), std::back_inserter(out));
    show(out);
    std::vector<int> diff;
    std::adjacent_difference(out.begin(), out.end(), std::back_inserter(diff));
    show(diff);
    std::iota(v.begin(), v.end(), 5);
    show(v);
    std::cout << std::gcd(12, 18) << std::lcm(4, 6) << ' ';
    std::vector<int> scan;
    std::inclusive_scan(v.begin(), v.end(), std::back_inserter(scan));
    show(scan);
    scan.clear();
    std::exclusive_scan(v.begin(), v.end(), std::back_inserter(scan), 1);
    show(scan);
}
)cpp", "10 24 10.5 n1234 24 1015 20 21 1 3 6 10 | 1 2 3 4 | 5 6 7 8 | 612 5 11 18 26 | 1 6 12 19 | "},
    {"TheAlgorithmsOnlyMoveWhatCannotBeCopied", Standard::Cpp14, std::nullopt, R"cpp(
#include <algorithm>
#include <iostream>
#include <memory>
#include <vector>
int main() {
    std::vector<std::unique_ptr<int>> v;
    for (int i = 0; i < 20; ++i) v.push_back(std::make_unique<int>(i * 7 % 20));
    std::sort(v.begin(), v.end(), [](const std::unique_ptr<int>& a, const std::unique_ptr<int>& b) { return *a < *b; });
    for (const auto& p : v) std::cout << *p << ' ';
    std::reverse(v.begin(), v.end());
    std::rotate(v.begin(), v.begin() + 5, v.end());
    v.erase(std::remove_if(v.begin(), v.end(), [](const std::unique_ptr<int>& p) { return *p % 2 == 0; }), v.end());
    for (const auto& p : v) std::cout << *p << ' ';
    auto it = std::find_if(v.begin(), v.end(), [](const auto& p) { return *p == 3; });
    std::cout << (it - v.begin());
}
)cpp", "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 13 11 9 7 5 3 1 19 17 15 5"},
    {"StepFromOnePlaceToAnother", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <iterator>
#include <string>
#include <vector>
template <class It>
void kind(It) {
    typedef typename std::iterator_traits<It>::value_type V;
    V x = V();
    std::cout << x << ' ';
}
template <class It>
const char* category(It) {
    using C = typename std::iterator_traits<It>::iterator_category;
    return std::is_same<C, std::random_access_iterator_tag>::value ? "random" : "other";
}
int main() {
    std::vector<int> v{1, 2, 3, 4, 5};
    auto it = std::next(v.begin());
    std::cout << *it << *std::next(it, 2) << *std::prev(v.end()) << *std::prev(v.end(), 3) << ' ';
    std::advance(it, 3);
    std::cout << *it << std::distance(v.begin(), it) << ' ';
    std::advance(it, -2);
    std::cout << *it << ' ';
    int raw[] = {7, 8, 9};
    for (auto i = std::begin(raw); i != std::end(raw); ++i) std::cout << *i;
    std::cout << std::size(raw) << std::size(v) << std::empty(v) << *std::data(v) << ' ';
    for (auto i = std::cbegin(v); i != std::cend(v); ++i) std::cout << *i;
    for (auto i = std::rbegin(v); i != std::rend(v); ++i) std::cout << *i;
    for (auto i = std::rbegin(raw); i != std::rend(raw); ++i) std::cout << *i;
    std::cout << ' ';
    kind(v.begin());
    kind(raw);
    kind(v.rbegin());
    std::cout << category(v.begin()) << category(raw) << ' ';
    std::vector<int> copied(std::make_reverse_iterator(v.end()), std::make_reverse_iterator(v.begin()));
    std::cout << copied.front() << ' ';
    std::iterator_traits<int*>::difference_type gap = it - v.begin();
    std::cout << gap;
}
)cpp", "2453 54 3 7893501 1234554321987 0 0 0 randomrandom 5 2"},
    {"IteratorsThatWrite", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <algorithm>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>
int main() {
    std::vector<int> v{1, 2, 3}, out;
    auto back = std::back_inserter(out);
    *back = 7;
    ++back;
    *back++ = 8;
    std::copy(v.begin(), v.end(), back);
    std::copy(v.begin(), v.end(), std::inserter(out, out.begin() + 1));
    for (int x : out) std::cout << x << ' ';
    std::string s;
    std::copy(v.begin(), v.end(), std::ostream_iterator<int>(std::cout));
    std::fill_n(std::back_inserter(s), 3, '*');
    std::cout << s;
    std::back_insert_iterator<std::vector<int>> named(out);
    named = 5;
    std::cout << out.back();
    std::vector<std::string> words{"a", "b"},
        taken(std::make_move_iterator(words.begin()), std::make_move_iterator(words.end()));
    std::cout << taken[1] << words[1].size();
}
)cpp", "7 1 2 3 8 1 2 3 123***5b0"},
    {"AnIteratorOfTheProgramSaysWhatItIs", Standard::Cpp11, std::nullopt, R"cpp(
#include <algorithm>
#include <iostream>
#include <iterator>
#include <numeric>
#include <vector>
class Count {
public:
    typedef std::forward_iterator_tag iterator_category;
    typedef int value_type;
    typedef std::ptrdiff_t difference_type;
    typedef const int* pointer;
    typedef const int& reference;
    explicit Count(int n) : n_(n) {}
    const int& operator*() const { return n_; }
    Count& operator++() {
        ++n_;
        return *this;
    }
    Count operator++(int) {
        Count old = *this;
        ++n_;
        return old;
    }
    bool operator==(const Count& o) const { return n_ == o.n_; }
    bool operator!=(const Count& o) const { return n_ != o.n_; }

private:
    int n_;
};
int main() {
    std::cout << std::accumulate(Count(1), Count(5), 0) << std::distance(Count(3), Count(9)) << *std::next(Count(1), 4)
              << ' ';
    std::vector<int> v(Count(0), Count(6));
    std::cout << v.size() << *std::find(Count(0), Count(10), 7)
              << std::count_if(Count(0), Count(10), [](int n) { return n % 3 == 0; }) << ' ';
    std::iterator_traits<Count>::value_type x = 5;
    std::cout << x;
}
)cpp", "1065 674 5"},
    {"OperatorsAsObjects", Standard::Cpp14, std::nullopt, R"cpp(
#include <algorithm>
#include <functional>
#include <iostream>
#include <map>
#include <string>
#include <vector>
int main() {
    std::cout << std::plus<int>()(2, 3) << std::minus<int>()(2, 3) << std::multiplies<>()(2, 1.5)
              << std::divides<int>()(7, 2) << std::modulus<int>()(7, 4) << std::negate<>()(4) << ' ';
    std::cout << std::equal_to<int>()(2, 2) << std::not_equal_to<>()(2, 2L) << std::less<>()(1, 2.5)
              << std::greater<>()(1, 2) << std::less_equal<int>()(2, 2) << std::greater_equal<>()(2, 3) << ' ';
    std::cout << std::logical_and<>()(1, 0) << std::logical_or<bool>()(true, false) << std::logical_not<>()(0)
              << std::bit_and<int>()(6, 3) << std::bit_or<int>()(6, 3) << std::bit_xor<int>()(6, 3) << ' ';
    std::vector<int> v{3, 1, 2};
    std::sort(v.begin(), v.end(), std::greater<>());
    std::cout << v[0] << v[2] << ' ';
    std::cout << std::plus<std::string>()("ab", "c") << std::plus<>()(std::string("x"), "y") << ' ';
    std::vector<int> out(3);
    std::transform(v.begin(), v.end(), v.begin(), out.begin(), std::multiplies<int>());
    std::cout << out[0];
}
)cpp", "5-1333-4 101010 011275 31 abcxy 9"},
    {"SmallestAndLargest", Standard::Cpp17, std::nullopt, R"cpp(
#include <algorithm>
#include <iostream>
#include <string>
constexpr int big = std::max(3, 4);
static_assert(std::min(3, 4) == 3);
int main() {
    int a = 2, b = 5;
    std::cout << big << std::max(a, b) << std::min(a, 1) << &std::max(a, b) - &b << ' ';
    std::cout << std::min({4, 2, 8}) << std::max({4, 2, 8}) << ' ' << std::max(3, 5, [](int x, int y) { return x > y; })
              << ' ';
    std::string s = "fig", t = "apple";
    const std::string& m = std::max(s, t);
    std::cout << m << (&m == &s) << std::min(s, t) << std::max(std::string("a"), std::string("b")) << ' ';
    std::cout << std::max<double>(1, 2.5) << std::max({s, t, std::string("pear")})
              << std::min({s, t}, [](const std::string& x, const std::string& y) { return x.size() < y.size(); });
}
)cpp", "4510 28 3 fig1appleb 2.5pearfig"},
    {"SmallHelpers", Standard::Cpp17, std::nullopt, R"cpp(
#include <cstddef>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>
struct Box {
    std::string what() { return "box"; }
    std::string what() const { return "const"; }
};
int main() {
    int a = 1;
    int old = std::exchange(a, 5);
    std::cout << old << a;
    std::string s = "x";
    std::string t = std::exchange(s, "yy");
    std::cout << s << t << ' ';
    Box b;
    std::cout << b.what() << std::as_const(b).what() << ' ';
    std::pair<std::string, double> p = std::make_pair("ab", 2);
    std::cout << p.first << p.second << ' ';
    std::pair<long, std::string> q(std::pair<int, const char*>(3, "c"));
    std::cout << q.first << q.second << ' ';
    std::ptrdiff_t d = -3;
    std::size_t n = 4;
    std::cout << d << n << ' ';
    std::pair<int, std::string> w{1, "one"};
    w = std::make_pair(2, std::string("two"));
    std::cout << w.first << w.second;
    std::swap(p.first, w.second);
    std::cout << p.first << ' ';
    auto [x, y] = std::pair{1, 2.5};
    std::cout << x << y;
    std::pair<int, std::string> big{7, std::string(3, 'z')};
    std::pair<int, std::string> moved = std::move(big);
    std::cout << moved.second << big.second.size();
}
)cpp", "15yyx boxconst ab2 3c -34 2twotwo 12.5zzz0"},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Algorithms, Samples, testing::ValuesIn(kSamples), row_name);
