/// @file ContainersTest.cpp
/// @brief Tests of std::list, std::deque, std::set, std::map, std::unordered_map, std::span...
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/ProgramTable.hpp"

using namespace cppi;
using cppi_test::Fault;
using cppi_test::Faults;
using cppi_test::Mistake;
using cppi_test::Mistakes;
using cppi_test::row_name;
using cppi_test::Sample;
using cppi_test::Samples;

namespace {

// clang-format off: each program is formatted on its own
const Sample kSamples[] = {
    {"List", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
#include <iterator>
#include <list>
#include <string>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
int main() {
    std::list<int> l{2, 3};
    l.push_back(4);
    l.push_front(1);
    show(l);
    std::cout << l.size() << l.front() << l.back() << ' ';
    auto it = std::next(l.begin());
    it = l.insert(it, 9);
    std::cout << *it << ' ';
    show(l);
    it = l.erase(it);
    std::cout << *it << ' ';
    l.pop_front();
    l.pop_back();
    show(l);
    l.insert(l.end(), {7, 7, 8});
    l.insert(l.begin(), 2, 5);
    show(l);
    l.remove(7);
    show(l);
    l.remove_if([](int x) { return x == 5; });
    show(l);
    l.reverse();
    show(l);
    l.sort();
    show(l);
    l.sort([](int a, int b) { return a > b; });
    show(l);
    std::list<int> other{6, 6, 1, 6};
    other.unique();
    show(other);
    l.splice(l.begin(), other);
    show(l);
    std::cout << other.size() << other.empty() << ' ';
    l.splice(l.end(), l, l.begin());
    show(l);
    std::list<int> a{1, 4, 6}, b{2, 4, 9};
    a.merge(b);
    show(a);
    std::cout << b.size() << ' ';
    std::list<int> copy = a;
    copy.front() = 0;
    std::cout << a.front() << copy.front() << (a == copy) << (copy < a) << ' ';
    std::list<int> moved = std::move(copy);
    std::cout << moved.size() << copy.size() << ' ';
    for (auto i = a.rbegin(); i != a.rend(); ++i) std::cout << *i;
    for (auto i = a.begin(); i != a.end();) {
        if (*i % 2 == 0)
            i = a.erase(i);
        else
            ++i;
    }
    std::cout << ' ';
    show(a);
    a.assign(3, 8);
    show(a);
    a.assign({1, 2});
    a.resize(3);
    show(a);
    a.emplace_back(5);
    a.emplace_front(4);
    a.emplace(a.begin(), 3);
    show(a);
    a.swap(l);
    show(a);
    a.clear();
    std::cout << a.size() << (a.begin() == a.end());
    std::list<std::string> words(2, "hi");
    words.back() += "!";
    show(words);
    std::list<int> n(3);
    show(n);
    std::list<int> from(words.size() + 1, 4);
    show(from);
}
)cpp", "1 2 3 4 | 414 9 1 9 2 3 4 | 2 2 3 | 5 5 2 3 7 7 8 | 5 5 2 3 8 | 2 3 8 | 8 3 2 | 2 3 8 | 8 3 2 | 6 1 6 | 6 1 6 8 3 2 | 01 1 6 8 3 2 6 | 1 2 4 4 6 9 | 0 1001 60 964421 1 9 | 8 8 8 | 1 2 0 | 3 4 1 2 0 5 | 1 6 8 3 2 6 | 01hi hi! | 0 0 0 | 4 4 4 | "},
    {"IteratorsOfAListStayValid", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
#include <list>
int main() {
    std::list<int> l{1, 2, 3};
    auto two = ++l.begin();
    int& ref = *two;
    l.push_front(0);
    l.push_back(9);
    l.erase(l.begin());
    l.erase(--l.end());
    std::cout << *two << ref;
    l.sort([](int a, int b) { return b < a; });
    std::cout << *two << *++two;
    std::list<int>::const_iterator c = l.begin();
    std::cout << *c << (c == l.cbegin()) << (c != l.end());
}
)cpp", "2221311"},
    {"C20OnAList", Standard::Cpp20, std::nullopt, R"cpp(
#include <iostream>
#include <list>
int main() {
    std::list l{1, 2, 3, 2};
    std::cout << std::erase(l, 2) << l.size() << std::erase_if(l, [](int x) { return x > 2; }) << l.size()
              << l.remove(1) << l.size();
}
)cpp", "221110"},
    {"Deque", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <deque>
#include <iostream>
#include <string>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
int main() {
    std::deque<int> d{2, 3};
    d.push_back(4);
    d.push_front(1);
    show(d);
    std::cout << d.size() << d.front() << d.back() << d[2] << d.at(1) << d.empty() << ' ';
    d.pop_front();
    d.pop_back();
    show(d);
    for (int i = 0; i < 50; ++i) {
        d.push_front(-i);
        d.push_back(i);
        if (i % 3 == 0) {
            d.pop_front();
            d.pop_back();
        }
    }
    std::cout << d.size() << ' ' << d.front() << ' ' << d.back() << ' ' << d[30] << ' ';
    int sum = 0;
    for (int x : d) sum += x * 2;
    std::cout << sum << ' ';
    std::deque<int> e(d.begin(), d.begin() + 5);
    show(e);
    auto it = e.insert(e.begin() + 2, 99);
    std::cout << *it << ' ';
    show(e);
    it = e.erase(e.begin());
    std::cout << *it << ' ';
    show(e);
    e.insert(e.end(), {7, 8});
    e.insert(e.begin(), 2, 5);
    show(e);
    e.erase(e.begin() + 1, e.end() - 2);
    show(e);
    std::deque<int> f = e;
    f[0] = 0;
    std::cout << (e == f) << (f < e) << (e != f) << ' ';
    std::deque<int> g = std::move(f);
    std::cout << g.size() << f.size() << ' ';
    g.resize(5);
    show(g);
    g.resize(1);
    show(g);
    g.assign(3, 6);
    show(g);
    g.assign({1, 2});
    g.swap(e);
    show(g);
    e.clear();
    std::cout << e.size() << (e.begin() == e.end()) << ' ';
    std::deque<std::string> w(2, "hi");
    w.front() += "!";
    w.emplace_back(3, 'z');
    w.emplace_front("a");
    show(w);
    std::deque<int> z(3);
    show(z);
    for (auto i = z.rbegin(); i != z.rend(); ++i) *i = i - z.rbegin();
    show(z);
    std::deque<int>::iterator a = z.begin(), b = z.end();
    std::cout << b - a << (a < b) << a[1] << *(a + 2) << *--b;
    const std::deque<int>& c = z;
    std::cout << c.front() << c.back() << c[0] << *c.begin() << *c.cbegin();
}
)cpp", "1 2 3 4 | 414320 2 3 | 68 -49 49 -4 10 -49 -47 -46 -44 -43 | 99 -49 -47 99 -46 -44 -43 | -47 -47 99 -46 -44 -43 | 5 5 -47 99 -46 -44 -43 7 8 | 5 7 8 | 011 30 0 7 8 0 0 | 0 | 6 6 6 | 5 7 8 | 01 a hi! hi zzz | 0 0 0 | 2 1 0 | 3110020222"},
    {"ReferencesToTheElementsOfADequeStayValid", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <algorithm>
#include <deque>
#include <iostream>
int main() {
    std::deque<int> d{7};
    int& r = d.front();
    for (int i = 0; i < 200; ++i) {
        d.push_back(i);
        d.push_front(-i);
    }
    r = 1000;
    std::cout << d[200] << ' ';
    std::sort(d.begin(), d.end());
    std::cout << d.front() << ' ' << d.back() << ' ' << d[100] << ' ' << (std::find(d.begin(), d.end(), 42) - d.begin())
              << ' ';
    std::reverse(d.begin(), d.end());
    std::cout << d[1];
}
)cpp", "1000 -199 1000 -99 242 199"},
    {"QueueAndStack", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <list>
#include <queue>
#include <stack>
#include <string>
#include <utility>
#include <vector>
int main() {
    std::queue<int> q;
    for (int i = 0; i < 100; ++i) {
        q.push(i);
        if (i % 2) q.pop();
    }
    std::cout << q.size() << q.front() << q.back() << q.empty() << ' ';
    q.front() = 5;
    std::cout << q.front() << ' ';
    std::queue<std::pair<int, std::string>> p;
    p.push({1, "a"});
    p.emplace(2, "b");
    p.push(std::make_pair(3, "c"));
    while (!p.empty()) {
        std::cout << p.front().first << p.front().second;
        p.pop();
    }
    std::cout << ' ';
    std::stack<int> s;
    s.push(1);
    s.push(2);
    s.emplace(3);
    s.top() += 4;
    std::cout << s.top() << s.size();
    s.pop();
    std::cout << s.top() << ' ';
    std::stack<int, std::vector<int>> v;
    v.push(8);
    std::cout << v.top();
    std::queue<int, std::list<int>> l;
    l.push(6);
    l.push(7);
    l.pop();
    std::cout << l.front() << ' ';
    std::queue<int> copy = q;
    copy.pop();
    std::cout << q.size() - copy.size();
    q.swap(copy);
    std::cout << q.front() << ' ';
    std::stack<int> t = s;
    std::cout << t.size() << (t == s) << (t != s);
    std::deque<int> d{1, 2, 3};
    std::stack<int> from(d);
    std::cout << from.top();
}
)cpp", "5050990 5 1a2b3c 732 87 151 2103"},
    {"PriorityQueue", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <functional>
#include <iostream>
#include <queue>
#include <string>
#include <vector>
struct Task {
    std::string name;
    int urgency;
    bool operator<(const Task& o) const { return urgency < o.urgency; }
};
int main() {
    std::priority_queue<int> q;
    for (int x : {3, 9, 1, 7, 9}) q.push(x);
    while (!q.empty()) {
        std::cout << q.top();
        q.pop();
    }
    std::cout << ' ';
    std::priority_queue<int, std::vector<int>, std::greater<int>> least;
    for (int x : {3, 9, 1}) least.push(x);
    std::cout << least.top() << least.size() << ' ';
    std::priority_queue<Task> tasks;
    tasks.push({"milk", 2});
    tasks.push({"water", 5});
    tasks.emplace(Task{"sleep", 1});
    std::cout << tasks.top().name << ' ';
    auto far = [](int a, int b) { return a % 10 < b % 10; };
    std::priority_queue<int, std::vector<int>, decltype(far)> last(far);
    last.push(41);
    last.push(29);
    last.push(7);
    std::cout << last.top() << ' ';
    std::vector<int> v{4, 8, 2};
    std::priority_queue<int> from(v.begin(), v.end());
    std::cout << from.top();
    std::priority_queue<int, std::vector<int>, std::greater<int>> g(v.begin(), v.end());
    std::cout << g.top();
    std::priority_queue<int> copy = from;
    copy.pop();
    std::cout << copy.top() << from.top();
}
)cpp", "99731 13 water 29 8248"},
    {"C17AndC20WithADeque", Standard::Cpp20, std::nullopt, R"cpp(
#include <deque>
#include <iostream>
#include <queue>
#include <stack>
#include <vector>
int main() {
    std::deque d{1, 2, 3, 2};
    std::cout << std::erase(d, 2) << d.size() << std::erase_if(d, [](int x) { return x == 3; }) << d.size()
              << d.emplace_back(4) << d.emplace_front(0) << ' ';
    std::vector<int> v{5, 6};
    std::stack s(std::deque<int>{1, 2});
    std::cout << s.top();
    std::queue q(d);
    std::cout << q.front() << q.size();
    std::priority_queue p(v.begin(), v.end());
    std::cout << p.top();
    auto less = [](int a, int b) { return a > b; };
    std::priority_queue r(less, v);
    std::cout << r.top();
}
)cpp", "221140 20365"},
    {"ElementsWithTheSamePriority", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <functional>
#include <iostream>
#include <queue>
#include <string>
#include <utility>
#include <vector>
struct Task {
    int priority;
    std::string name;
    bool operator<(const Task& o) const { return priority < o.priority; }
};
int main() {
    bool more = false;
    std::priority_queue<Task> q;
    const char* names[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j"};
    for (int i = 0; i < 10; ++i) q.push(Task{i % 3, names[i]});
    while (!q.empty()) {
        std::cout << q.top().name;
        q.pop();
        if (!more && q.size() == 5) {
            q.push(Task{2, "z"});
            more = true;
        }
    }
    std::cout << ' ';
    auto later = [](const std::pair<int, char>& a, const std::pair<int, char>& b) { return a.first > b.first; };
    std::priority_queue<std::pair<int, char>, std::vector<std::pair<int, char>>, decltype(later)> p(later);
    for (int i = 0; i < 12; ++i) p.emplace(i * 7 % 4, 'a' + i);
    while (p.size() > 0) {
        std::cout << p.top().second;
        p.pop();
    }
    std::priority_queue<int, std::vector<int>, std::greater<int>> small;
    for (int x : {5, 1, 4, 1, 3}) small.push(x);
    while (!small.empty()) {
        std::cout << ' ' << small.top();
        small.pop();
    }
    std::priority_queue<int> one;
    one.push(3);
    one.pop();
    std::cout << one.empty();
}
)cpp", "cfibezhgjad aeildhgckjbf 1 1 3 4 51"},
    {"Set", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
#include <set>
#include <string>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
int main() {
    std::set<int> s{5, 1, 3, 1, 5};
    show(s);
    std::cout << s.size() << s.empty() << ' ';
    auto r = s.insert(4);
    std::cout << *r.first << r.second;
    r = s.insert(3);
    std::cout << *r.first << r.second << ' ';
    show(s);
    std::cout << s.count(3) << s.count(9) << (s.find(4) != s.end()) << (s.find(8) == s.end()) << ' ';
    std::cout << s.erase(3) << s.erase(3) << ' ';
    auto next = s.erase(s.find(1));
    std::cout << *next << ' ';
    show(s);
    s.insert({9, 7, 8});
    show(s);
    std::cout << *s.lower_bound(6) << *s.upper_bound(7) << *s.begin() << *s.rbegin() << *--s.end() << ' ';
    for (auto i = s.rbegin(); i != s.rend(); ++i) std::cout << *i;
    std::cout << ' ';
    std::vector<int> v{3, 3, 2};
    std::set<int> from(v.begin(), v.end());
    show(from);
    from.insert(v.begin(), v.end());
    from.emplace(1);
    show(from);
    std::set<int> copy = s;
    copy.erase(4);
    std::cout << s.size() << copy.size() << (s == copy) << (s != copy) << (s < copy) << ' ';
    std::set<int> moved = std::move(copy);
    std::cout << moved.size() << copy.size() << ' ';
    moved.swap(from);
    show(moved);
    std::set<std::string> words{"pear", "fig", "apple"};
    show(words);
    std::cout << words.count("fig") << ' ';
    s.erase(s.begin(), s.find(8));
    show(s);
    s.clear();
    std::cout << s.size() << (s.begin() == s.end());
    std::set<int>::iterator it = from.begin();
    ++it;
    std::cout << *it;
    auto range = from.equal_range(4);
    std::cout << *range.first << *range.second;
}
)cpp", "1 3 5 | 30 4130 1 3 4 5 | 1011 10 4 4 5 | 4 5 7 8 9 | 78499 98754 2 3 | 1 2 3 | 54011 40 1 2 3 | apple fig pear | 1 8 9 | 01755"},
    {"ASetInAnotherOrder", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <functional>
#include <iostream>
#include <set>
#include <string>
struct Cow {
    std::string name;
    int age;
    bool operator<(const Cow& o) const { return age < o.age; }
};
struct ByLength {
    bool operator()(const std::string& a, const std::string& b) const { return a.size() < b.size(); }
};
bool lower(int a, int b) {
    return a % 10 < b % 10;
}
int main() {
    std::set<int, std::greater<int>> down{1, 5, 3};
    for (int x : down) std::cout << x;
    std::cout << ' ';
    std::set<std::string, ByLength> lengths{"aaa", "b", "cc", "ddd"};
    for (const auto& w : lengths) std::cout << w << ' ';
    std::set<Cow> cows;
    cows.insert(Cow{"Lola", 5});
    cows.insert(Cow{"Mia", 2});
    cows.insert({"Ana", 5});
    for (const Cow& c : cows) std::cout << c.name << c.age << ' ';
    auto last = [](int a, int b) { return a % 10 < b % 10; };
    std::set<int, decltype(last)> digits(last);
    digits.insert(23);
    digits.insert(41);
    digits.insert(13);
    for (int x : digits) std::cout << x << ' ';
    std::set<int, bool (*)(int, int)> p(lower);
    p.insert(9);
    p.insert(18);
    std::cout << *p.begin();
}
)cpp", "531 b cc aaa Mia2 Lola5 41 23 18"},
    {"ManyElementsInASet", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <iostream>
#include <set>
int main() {
    std::set<int> s;
    long long x = 7;
    int added = 0;
    for (int i = 0; i < 120; ++i) {
        x = (x * 1103515245 + 12345) % 2147483648;
        added += s.insert(static_cast<int>(x % 90)).second;
    }
    int before = -1;
    bool order = true;
    int n = 0;
    for (int v : s) {
        order = order && before < v;
        before = v;
        ++n;
    }
    std::cout << added << ' ' << s.size() << ' ' << n << order << ' ';
    for (int i = 0; i < 90; i += 3) s.erase(i);
    n = 0;
    before = -1;
    for (int v : s) {
        order = order && before < v && v % 3 != 0;
        before = v;
        ++n;
    }
    std::cout << s.size() << ' ' << n << order << ' ' << *s.lower_bound(60) << ' ' << s.count(50) << s.count(51);
    while (!s.empty()) s.erase(s.begin());
    std::cout << s.size();
}
)cpp", "63 63 631 39 391 61 000"},
    {"Multiset", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
#include <iterator>
#include <set>
int main() {
    std::multiset<int> m{3, 1, 3, 2, 3};
    for (int x : m) std::cout << x;
    std::cout << ' ' << m.size() << m.count(3) << m.count(7) << ' ';
    auto it = m.insert(2);
    std::cout << *it << m.count(2) << ' ';
    m.erase(m.find(3));
    std::cout << m.count(3) << m.erase(3) << m.size() << ' ';
    auto r = m.equal_range(2);
    std::cout << std::distance(r.first, r.second) << std::distance(m.begin(), m.end());
    m.emplace(0);
    std::cout << *m.begin();
}
)cpp", "12333 530 22 223 230"},
    {"SetOfC14ToC23", Standard::Cpp23, std::nullopt, R"cpp(
#include <functional>
#include <iostream>
#include <set>
#include <string>
#include <utility>
int main() {
    std::set<int> s{1, 2, 3, 4};
    std::cout << s.contains(2) << s.contains(9) << std::erase_if(s, [](int x) { return x % 2 == 0; }) << s.size()
              << ' ';
    std::set<std::string, std::less<>> names{"ana", "leo"};
    std::cout << names.contains("leo") << names.count("x") << (names.find("ana") == names.begin()) << ' ';
    std::set deduced{3, 1, 2};
    std::cout << *deduced.begin() << ' ';
    std::set<int> other{2, 9};
    s.merge(other);
    for (int x : s) std::cout << x;
    std::cout << other.size() << ' ';
    auto [where, added] = s.insert(5);
    std::cout << *where << added << ((s <=> deduced) < 0);
}
)cpp", "1022 101 1 12390 510"},
    {"Map", Standard::Cpp11, Feature::RangeFor, R"cpp(
#include <iostream>
#include <map>
#include <string>
#include <utility>
int main() {
    std::map<std::string, int> m;
    m["pear"] = 3;
    m["fig"] = 5;
    ++m["apple"];
    m["fig"] += 2;
    for (const auto& p : m) std::cout << p.first << p.second << ' ';
    for (std::map<std::string, int>::iterator it = m.begin(); it != m.end(); ++it) it->second *= 10;
    for (const std::pair<const std::string, int>& p : m) std::cout << p.second << ' ';
    for (const std::pair<std::string, int>& p : m) std::cout << p.second << ' ';
    auto r = m.insert({"kiwi", 1});
    std::cout << r.first->first << r.second;
    r = m.insert(std::make_pair("kiwi", 9));
    std::cout << r.first->second << r.second << ' ';
    m.insert(std::pair<std::string, int>("plum", 4));
    m.emplace("melon", 6);
    std::cout << m.size() << m.count("plum") << m.count("x") << ' ';
    auto it = m.find("plum");
    if (it != m.end()) {
        std::cout << it->first << it->second;
        m.erase(it);
    }
    std::cout << (m.find("plum") == m.end()) << m.erase("fig") << m.erase("fig") << m.size() << ' ';
    std::cout << m.at("kiwi") << m["new"] << m.size() << m.begin()->first << m.rbegin()->first << ' ';
    const std::map<std::string, int>& c = m;
    std::cout << c.at("kiwi") << c.find("kiwi")->second << (c.begin() == c.cbegin()) << ' ';
    std::map<int, char> letters{{2, 'b'}, {1, 'a'}, {3, 'c'}};
    std::cout << letters[1] << letters.lower_bound(2)->second << letters.upper_bound(2)->second << ' ';
    std::map<int, char> copy = letters;
    copy.erase(1);
    copy[9] = 'z';
    std::cout << letters.size() << copy.size() << (copy == letters) << (letters < copy) << ' ';
    copy.clear();
    std::cout << copy.empty() << copy.size();
}
)cpp", "apple1 fig7 pear3 10 70 30 10 70 30 kiwi110 610 plum41104 105applepear 111 abc 3301 10"},
    {"ReferencesToWhatAMapHoldsStayValid", Standard::Cpp11, Feature::Auto, R"cpp(
#include <iostream>
#include <map>
#include <string>
int main() {
    std::map<int, std::string> m;
    std::string& first = m[50];
    first = "fifty";
    auto it = m.find(50);
    for (int i = 0; i < 40; ++i) m[i * 7 % 41] = "x";
    std::cout << first << it->second << m.size();
    m.erase(7);
    m.erase(14);
    first += "!";
    std::cout << m[50] << it->first;
    for (auto i = m.begin(); i != m.end();) {
        if (i->first % 2 == 0)
            i = m.erase(i);
        else
            ++i;
    }
    std::cout << ' ' << m.size() << ' ';
    int sum = 0;
    for (auto& p : m) sum += p.first;
    std::cout << sum;
}
)cpp", "fiftyfifty41fifty!50 19 393"},
    {"AtThrowsWhenTheKeyIsMissing", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
int main() {
    std::map<std::string, int> m{{"a", 1}};
    try {
        std::cout << m.at("a");
        std::cout << m.at("b");
    } catch (const std::out_of_range& e) {
        std::cout << " missing";
    }
}
)cpp", "1 missing"},
    {"MapOfC17AndC20", Standard::Cpp20, std::nullopt, R"cpp(
#include <iostream>
#include <map>
#include <string>
#include <vector>
int main() {
    std::map<std::string, std::vector<int>> groups;
    groups["a"].push_back(1);
    groups["b"].push_back(2);
    groups["a"].push_back(3);
    for (const auto& [name, values] : groups) {
        std::cout << name << values.size();
    }
    std::cout << ' ';
    for (auto& [name, values] : groups) values.clear();
    std::cout << groups["a"].size() << ' ';
    std::map<int, int> m;
    auto [at, added] = m.try_emplace(1, 5);
    std::cout << at->second << added;
    m.insert_or_assign(1, 8);
    m.insert_or_assign(2, 9);
    std::cout << m[1] << m[2] << m.contains(1) << m.contains(7) << ' ';
    std::cout << std::erase_if(m, [](const auto& p) { return p.second == 9; }) << m.size() << ' ';
    if (auto it = m.find(1); it != m.end()) std::cout << it->second;
    std::map<std::string, std::map<int, std::string>> nested;
    nested["x"][3] = "deep";
    std::cout << nested["x"][3] << nested.at("x").size() << ' ';
    std::map<char, int> letters;
    for (char c : std::string("banana")) letters[c]++;
    for (auto [c, n] : letters) std::cout << c << n;
}
)cpp", "a2b1 0 518910 11 8deep1 a3b1n2"},
    {"Multimap", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <map>
#include <string>
int main() {
    std::multimap<std::string, int> m;
    m.insert({"b", 1});
    m.insert({"a", 2});
    m.insert({"b", 3});
    m.emplace("b", 0);
    for (const auto& p : m) std::cout << p.first << p.second << ' ';
    std::cout << m.count("b") << m.size() << ' ';
    auto r = m.equal_range("b");
    for (auto i = r.first; i != r.second; ++i) std::cout << i->second;
    std::cout << ' ' << m.find("b")->second << m.erase("b") << m.size();
}
)cpp", "a2 b1 b3 b0 34 130 131"},
    {"MapsInAnotherOrderAndWithOtherKeys", Standard::Cpp11, Feature::EnumClass, R"cpp(
#include <functional>
#include <iostream>
#include <map>
#include <string>
enum class Crop { Hay, Corn };
struct Place {
    int x, y;
    bool operator<(const Place& o) const { return x < o.x || (x == o.x && y < o.y); }
};
int main() {
    std::map<int, std::string, std::greater<int>> down{{1, "a"}, {3, "c"}, {2, "b"}};
    for (auto& p : down) std::cout << p.first << p.second;
    std::cout << ' ';
    std::map<Crop, int> stock{{Crop::Corn, 4}, {Crop::Hay, 2}};
    std::cout << stock[Crop::Hay] << stock.begin()->second << ' ';
    std::map<Place, char> farm;
    farm[{2, 1}] = 'c';
    farm[{0, 5}] = 'a';
    farm[{2, 0}] = 'b';
    for (auto& p : farm) std::cout << p.second << p.first.x << p.first.y;
    std::cout << ' ';
    std::map<std::string, std::function<int(int)>> jobs;
    jobs["twice"] = [](int n) { return n * 2; };
    jobs["next"] = [](int n) { return n + 1; };
    std::cout << jobs["twice"](4) << jobs.at("next")(4) << ' ';
    std::map<std::pair<int, int>, int> grid;
    grid[{1, 2}] = 7;
    grid[std::make_pair(0, 9)] = 8;
    std::cout << grid.begin()->second << grid.count({1, 2});
}
)cpp", "3c2b1a 22 a05b20c21 85 81"},
    {"UnorderedSet", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <unordered_set>
#include <vector>
template <class C>
void show(const C& c) {
    for (const auto& x : c) std::cout << x << ' ';
    std::cout << "| ";
}
int main() {
    std::unordered_set<int> s{5, 1, 3, 1};
    show(s);
    std::cout << s.size() << s.empty() << s.count(3) << s.count(4) << (s.find(5) != s.end()) << *s.find(5)
              << (s.find(9) == s.end()) << ' ';
    auto r = s.insert(7);
    std::cout << *r.first << r.second;
    r = s.insert(7);
    std::cout << *r.first << r.second << s.erase(1) << s.erase(1) << ' ';
    show(s);
    for (int i = 0; i < 40; ++i) s.insert(i * 7 % 50);
    show(s);
    std::cout << s.size() << ' ';
    for (auto i = s.begin(); i != s.end();) {
        if (*i % 3)
            i = s.erase(i);
        else
            ++i;
    }
    show(s);
    std::unordered_set<int> t = s;
    show(t);
    t.insert(100);
    std::cout << (s == t) << (s != t) << ' ';
    std::unordered_set<int> u = std::move(t);
    std::cout << u.size() << t.size() << ' ';
    std::vector<int> v{4, 2, 4, 9};
    std::unordered_set<int> w(v.begin(), v.end());
    show(w);
    w.insert({8, 10, 12});
    show(w);
    w.emplace(77);
    u.swap(w);
    show(u);
    u.clear();
    std::cout << u.size() << u.empty() << (u.begin() == u.end()) << ' ';
    std::unordered_set<int> a{1, 2, 3}, b{3, 2, 1};
    std::cout << (a == b);
    u = a;
    show(u);
    a = {6, 6};
    show(a);
    b.reserve(100);
    std::cout << (b.bucket_count() >= 100) << ' ';
    show(b);
}
)cpp", "3 1 5 | 3010151 717010 7 3 5 | 23 16 9 2 45 38 31 24 17 10 46 6 35 49 20 28 21 14 13 42 0 7 3 32 5 34 27 41 12 48 19 26 33 4 40 11 47 18 25 39 | 40 9 45 24 6 21 42 0 3 27 12 48 33 18 39 | 9 45 24 6 21 42 0 3 27 12 48 33 18 39 | 01 150 9 2 4 | 12 10 8 9 2 4 | 77 12 10 8 9 2 4 | 011 13 2 1 | 6 | 1 3 2 1 | "},
    {"UnorderedMap", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
int main() {
    std::unordered_map<std::string, int> m;
    m["wheat"] = 3;
    m["corn"]++;
    m["corn"] += 2;
    m["hay"] = 1;
    std::cout << m.size() << m["corn"] << m.at("wheat") << m.count("x") << ' ';
    for (const auto& p : m) std::cout << p.first << p.second << ' ';
    for (auto& p : m) p.second *= 2;
    std::cout << m["hay"] << ' ';
    auto it = m.find("wheat");
    if (it != m.end()) std::cout << it->first << it->second << ' ';
    std::cout << m.erase("wheat") << m.erase("wheat") << m.size() << ' ';
    auto r = m.insert({"oats", 5});
    std::cout << r.first->first << r.second;
    r = m.emplace("oats", 9);
    std::cout << r.first->second << r.second << ' ';
    try {
        m.at("none");
    } catch (const std::out_of_range& e) {
        std::cout << "missing ";
    }
    std::unordered_map<int, std::string> names{{1, "one"}, {2, "two"}, {3, "three"}};
    for (std::unordered_map<int, std::string>::iterator i = names.begin(); i != names.end(); ++i)
        std::cout << i->first << i->second << ' ';
    const auto& c = names;
    std::cout << c.at(2) << c.find(3)->second << (c.find(4) == c.end());
    names.clear();
    std::cout << names.size();
}
)cpp", "3330 hay1 corn3 wheat3 2 wheat6 102 oats150 missing 3three 2two 1one twothree10"},
    {"CountWords", Standard::Cpp17, Feature::StructuredBindings, R"cpp(
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
int main() {
    std::vector<std::string> words{"the",       "cow",  "and",     "the", "hen",  "and",   "the",
                                   "farmer",    "walk", "to",      "the", "well", "where", "another",
                                   "neighbour", "is",   "waiting", "a",   "long", "time"};
    std::unordered_map<std::string, int> count;
    for (const auto& w : words) ++count[w];
    for (const auto& [w, n] : count) std::cout << w << n << ' ';
    std::unordered_map<char, std::vector<std::string>> groups;
    for (const auto& w : words) groups[w[0]].push_back(w);
    for (auto& [c, list] : groups) std::cout << c << list.size();
    if (auto it = count.find("cow"); it != count.end()) {
        std::cout << ' ' << it->second;
    }
    auto [at, added] = count.try_emplace("cow", 7);
    std::cout << at->second << added;
    count.insert_or_assign("cow", 9);
    std::cout << count["cow"];
}
)cpp", "time1 long1 a1 the4 to1 waiting1 cow1 and2 hen1 walk1 farmer1 where1 another1 neighbour1 well1 is1 l1i1w4f1h1n1a4c1t6 1109"},
    {"UnorderedWithKeysOfTheProgram", Standard::Cpp17, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
struct Place {
    int x, y;
    bool operator==(const Place& o) const { return x == o.x && y == o.y; }
};
namespace std {
template <>
struct hash<Place> {
    size_t operator()(const Place& p) const { return p.x * 31 + p.y; }
};
}  // namespace std
struct Cow {
    std::string name;
    int age;
};
struct ByName {
    std::size_t operator()(const Cow& c) const { return std::hash<std::string>()(c.name); }
};
struct SameName {
    bool operator()(const Cow& a, const Cow& b) const { return a.name == b.name; }
};
enum class Crop { Hay, Corn };
int main() {
    std::unordered_set<Place> seen;
    seen.insert({1, 2});
    seen.insert(Place{1, 2});
    seen.insert({2, 1});
    std::cout << seen.size() << seen.count({2, 1}) << ' ';
    std::unordered_map<Place, std::string> map;
    map[{0, 0}] = "home";
    map[Place{3, 4}] = "well";
    std::cout << map[{3, 4}] << map.size() << ' ';
    std::unordered_set<Cow, ByName, SameName> cows;
    cows.insert({"Lola", 3});
    cows.insert({"Lola", 5});
    std::cout << cows.size() << cows.begin()->age << ' ';
    std::unordered_map<Crop, int> stock{{Crop::Hay, 4}};
    stock[Crop::Corn] = 2;
    std::cout << stock[Crop::Hay] + stock[Crop::Corn] << ' ';
    auto h = [](int x) { return static_cast<std::size_t>(x % 3); };
    std::unordered_set<int, decltype(h)> few(10, h);
    few.insert(1);
    few.insert(4);
    std::cout << few.size();
    std::cout << (std::hash<int>{}(7) == std::hash<int>{}(7)) << std::hash<int>{}(42)
              << (std::hash<std::string>{}("a") != std::hash<std::string>{}("b")) << ' '
              << std::hash<std::string>{}("a somewhat longer text") << ' ' << std::hash<char>()('a')
              << std::hash<bool>()(true) << std::hash<double>()(0.0);
}
)cpp", "21 well2 13 6 21421 9689526204902911151 9710"},
    {"UnorderedMultisetAndUnorderedMultimap", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
int main() {
    std::unordered_multiset<int> m{3, 1, 3, 2, 3};
    for (int x : m) std::cout << x;
    std::cout << ' ' << m.size() << m.count(3) << ' ';
    for (int i = 0; i < 20; ++i) m.insert(i % 4);
    for (int x : m) std::cout << x;
    std::cout << ' ' << m.erase(2) << m.size() << ' ';
    std::unordered_multimap<std::string, int> p;
    p.insert({"b", 1});
    p.emplace("a", 2);
    p.insert({"b", 3});
    p.insert({"b", 4});
    auto r = p.equal_range("b");
    for (auto i = r.first; i != r.second; ++i) std::cout << i->second;
    std::cout << p.count("b") << p.size();
    for (int i = 0; i < 30; ++i) p.emplace(i % 2 ? "b" : "c", i);
    auto q = p.equal_range("c");
    std::cout << ' ';
    for (auto i = q.first; i != q.second; ++i) std::cout << i->second << ' ';
}
)cpp", "21333 53 0000033333333111111222222 619 14334 28 26 24 22 20 18 0 16 14 12 10 8 6 4 2 "},
    {"UnorderedOfC20", Standard::Cpp20, std::nullopt, R"cpp(
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
int main() {
    std::unordered_set<int> s{1, 2, 3, 4, 5};
    std::cout << s.contains(3) << s.contains(9) << std::erase_if(s, [](int x) { return x % 2 == 0; }) << s.size()
              << ' ';
    std::unordered_map<std::string, int> m{{"a", 1}};
    std::cout << m.contains("a") << m.contains("b") << ' ';
    std::unordered_set<int> other{9, 1};
    s.merge(other);
    std::cout << s.size() << other.size() << ' ';
    std::cout << s.bucket_count() << ' ' << s.load_factor() * 13 << ' ' << s.max_load_factor() << ' ' << s.bucket(5)
              << s.bucket_size(5);
    std::unordered_set<std::string> names;
    for (int i = 0; i < 30; ++i) names.insert("cow number " + std::to_string(i * 37));
    std::cout << ' ';
    for (const auto& n : names) std::cout << n.substr(11) << ' ';
    std::unordered_map<int, int> memo;
    for (int i = 0; i < 150; ++i) memo[i * i % 307] += i;
    long sum = 0;
    int k = 0;
    for (auto [a, b] : memo)
        if (++k % 9 == 0) sum = sum * 31 % 1000003 + a + b;
    std::cout << sum << ' ' << memo.size() << ' ' << memo.bucket_count();
}
)cpp", "1023 10 41 13 4 1 51 1073 407 370 444 888 296 222 592 333 148 111 185 814 37 0 518 259 481 555 629 666 777 703 740 851 74 925 999 962 1036 615809 150 257"},
    {"AtDoesNotFindTheKey", Standard::Cpp11, std::nullopt, R"cpp(
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <unordered_map>
int main() {
    std::map<std::string, int> m;
    try {
        m.at("hay");
    } catch (const std::out_of_range& e) {
        std::cout << "no hay ";
    }
    const std::unordered_map<int, int> u{{1, 2}};
    try {
        std::cout << u.at(1);
        u.at(2);
    } catch (const std::out_of_range& e) {
        std::cout << " no 2";
    }
}
)cpp", "no hay 2 no 2"},
    {"ASpanLooksAtTheElementsOfOthers", Standard::Cpp20, std::nullopt, R"cpp(
#include <array>
#include <iostream>
#include <span>
#include <vector>
int sum(std::span<const int> s) {
    int total = 0;
    for (int x : s) total += x;
    return total;
}
void grow(std::span<int> s) {
    for (int& x : s) ++x;
}
int main() {
    int a[] = {1, 2, 3};
    std::vector<int> v = {4, 5};
    std::array<int, 2> r = {6, 7};
    const std::vector<int> c = {8};
    std::cout << sum(a) << sum(v) << sum(r) << sum(c) << sum({v.data() + 1, 1});
    grow(a);
    grow(v);
    std::cout << a[0] << v[1];
    std::span s(v);
    s[0] = 9;
    std::cout << v[0] << s.size() << s.front() << s.back() << s.empty() << std::span<int>().empty();
    std::span t(a);
    std::cout << t.size() << t.first(2).back() << t.last(1)[0] << t.subspan(1).size() << t.subspan(1, 1)[0]
              << *t.rbegin() << t.size_bytes();
    for (const auto& x : std::span(c)) std::cout << x;
}
)cpp", "69138526929601334234128"},
    {"ASpanOfASizeThatIsKnown", Standard::Cpp20, std::nullopt, R"cpp(
#include <iostream>
#include <span>
int area(std::span<const int, 2> s) {
    return s[0] * s[1];
}
template <class T>
T biggest(std::span<T> s) {
    T best = s[0];
    for (const T& x : s)
        if (best < x) best = x;
    return best;
}
int main() {
    int a[2] = {3, 4};
    std::cout << area(a);
    double d[] = {1.5, 9.5, 2};
    std::cout << biggest(std::span<double>(d)) << std::span(d).size();
    std::span<int> from(a, a + 1);
    std::cout << from.size();
}
)cpp", "129.531"},
    {"AnyKeepsAValueOfAnyType", Standard::Cpp17, std::nullopt, R"cpp(
#include <any>
#include <iostream>
#include <string>
#include <vector>
struct Cow {
    int n;
};
int main() {
    std::any a;
    std::cout << a.has_value();
    a = 5;
    std::cout << std::any_cast<int>(a);
    a = std::string("hen");
    std::cout << std::any_cast<std::string>(a) << std::any_cast<const std::string&>(a).size();
    std::any_cast<std::string&>(a) += "s";
    std::any b = a;
    a = Cow{7};
    std::cout << std::any_cast<Cow>(a).n << std::any_cast<std::string>(b);
    if (int* p = std::any_cast<int>(&a))
        std::cout << *p;
    else
        std::cout << "no int";
    if (const Cow* c = std::any_cast<Cow>(&a)) std::cout << c->n;
    try {
        std::any_cast<double>(a);
    } catch (const std::bad_any_cast& e) {
        std::cout << e.what();
    }
    b.reset();
    std::cout << b.has_value();
    std::vector<std::any> v = {1, 2.5, std::string("x")};
    std::cout << v.size() << std::any_cast<double>(v[1]);
    v[0].emplace<std::string>(2, 'z');
    std::cout << std::any_cast<std::string>(v[0]);
    auto m = std::make_any<int>(4);
    std::cout << std::any_cast<int>(m);
    std::any t = "text";
    std::cout << std::any_cast<const char*>(t);
}
)cpp", "05hen37hensno int7bad any_cast032.5zz4text"},
};

const Mistake kMistakes[] = {
    {"ASetOfAClassThatCannotBeCompared", Standard::Cpp11, R"cpp(
#include <set>
struct Point {
    int x;
};
int main() {
    std::set<Point> s;
    s.insert(Point{1});
    return s.size();
}
)cpp", DiagCode::NoOperator},
    {"AMapWithAKeyThatCannotBeCompared", Standard::Cpp11, R"cpp(
#include <map>
struct Point {
    int x;
};
int main() {
    std::map<Point, int> m;
    m[Point{1}] = 2;
    return m.size();
}
)cpp", DiagCode::NoOperator},
    {"AnUnorderedSetOfAClassWithoutHash", Standard::Cpp11, R"cpp(
#include <unordered_set>
struct Point {
    int x;
    bool operator==(const Point& o) const { return x == o.x; }
};
int main() {
    std::unordered_set<Point> s;
    s.insert(Point{1});
    return s.size();
}
)cpp", DiagCode::UnknownType},
    {"AnUnorderedMapOfAClassWithoutEquality", Standard::Cpp11, R"cpp(
#include <unordered_map>
struct Point {
    int x;
};
struct Hash {
    std::size_t operator()(const Point& p) const { return p.x; }
};
int main() {
    std::unordered_map<Point, int, Hash> m;
    m[Point{1}] = 2;
    return m.size();
}
)cpp", DiagCode::NoOperator},
    {"TheElementsOfASetDoNotChange", Standard::Cpp11, R"cpp(
#include <set>
int main() {
    std::set<int> s{1, 2};
    *s.begin() = 5;
    return s.size();
}
)cpp", DiagCode::NotAssignable},
    {"TheKeyOfAMapDoesNotChange", Standard::Cpp11, R"cpp(
#include <map>
int main() {
    std::map<int, int> m{{1, 2}};
    m.begin()->first = 5;
    return m.size();
}
)cpp", DiagCode::NotAssignable},
    {"TheOperatorOfAMapNeedsOneThatCanChange", Standard::Cpp11, R"cpp(
#include <map>
int get(const std::map<int, int>& m) {
    return m[1];
}
int main() {
    std::map<int, int> m{{1, 2}};
    return get(m);
}
)cpp", DiagCode::NotAssignable},
    {"AListHasNoPositions", Standard::Cpp11, R"cpp(
#include <list>
int main() {
    std::list<int> l{1, 2};
    return l[0];
}
)cpp", DiagCode::NotSubscriptable},
    {"AListIsNotSortedFromOutside", Standard::Cpp11, R"cpp(
#include <algorithm>
#include <list>
int main() {
    std::list<int> l{2, 1};
    std::sort(l.begin(), l.end());
    return l.front();
}
)cpp", DiagCode::ConstraintsNotSatisfied},
    {"ASetHasNoPushBack", Standard::Cpp11, R"cpp(
#include <set>
int main() {
    std::set<int> s;
    s.push_back(1);
    return s.size();
}
)cpp", DiagCode::NoMember},
    {"AStackHasNoBegin", Standard::Cpp11, R"cpp(
#include <stack>
int main() {
    std::stack<int> s;
    for (int x : s) return x;
    return 0;
}
)cpp", DiagCode::UnknownFunction},
    {"AStringViewDoesNotChangeItsLetters", Standard::Cpp17, R"cpp(
#include <string_view>
int main() {
    std::string_view v = "hen";
    v[0] = 'p';
    return v.size();
}
)cpp", DiagCode::NotAssignable},
    {"AStringIsNotMadeFromAStringViewByItself", Standard::Cpp17, R"cpp(
#include <string>
#include <string_view>
int letters(std::string s) {
    return s.size();
}
int main() {
    std::string_view v = "hen";
    return letters(v);
}
)cpp", DiagCode::ArgumentTypeMismatch},
    {"ANumberIsNotReadFromANumber", Standard::Cpp11, R"cpp(
#include <string>
int main() {
    return std::stoi(5);
}
)cpp", DiagCode::ArgumentTypeMismatch},
    {"TheTextOfAFormatIsNotAVariable", Standard::Cpp20, R"cpp(
#include <format>
#include <string>
int main() {
    std::string how = "{}";
    return std::format(how, 5).size();
}
)cpp", DiagCode::DeletedFunction},
    {"AClassWithoutFormatter", Standard::Cpp20, R"cpp(
#include <format>
struct Cow {
    int milk;
};
int main() {
    return std::format("{}", Cow{3}).size();
}
)cpp", DiagCode::ConstraintsNotSatisfied},
    {"AStreamIsNotCopied", Standard::Cpp11, R"cpp(
#include <sstream>
int main() {
    std::stringstream a;
    std::stringstream b = a;
    return 0;
}
)cpp", DiagCode::DeletedFunction},
    {"AClassThatIsNotWrittenInAStream", Standard::Cpp11, R"cpp(
#include <iostream>
#include <sstream>
struct Cow {
    int milk;
};
int main() {
    std::ostringstream out;
    out << Cow{3};
    return 0;
}
)cpp", DiagCode::NoOperator},
    {"AValueThatIsNotReadFromAStream", Standard::Cpp11, R"cpp(
#include <sstream>
struct Cow {
    int milk;
};
int main() {
    std::istringstream in("5");
    Cow c;
    in >> c;
    return 0;
}
)cpp", DiagCode::NoOperator},
    {"ASetInC20IsAskedInAnotherVersion", Standard::Cpp17, R"cpp(
#include <set>
int main() {
    std::set<int> s{1};
    return s.contains(1);
}
)cpp", DiagCode::LibraryRequiresStandard},
    {"AMapThatIsNotThereYet", Standard::Cpp98, R"cpp(
#include <unordered_map>
int main() {
    std::unordered_map<int, int> m;
    return m.size();
}
)cpp", DiagCode::LibraryRequiresStandard},
    {"ATextViewThatIsNotThereYet", Standard::Cpp11, R"cpp(
#include <string_view>
int main() {
    std::string_view v = "a";
    return v.size();
}
)cpp", DiagCode::LibraryRequiresStandard},
    {"AHashThatGivesAText", Standard::Cpp11, R"cpp(
#include <string>
#include <unordered_set>
struct Hash {
    std::string operator()(int x) const { return "a"; }
};
int main() {
    std::unordered_set<int, Hash> s;
    s.insert(1);
    return s.size();
}
)cpp", DiagCode::CannotConvert},
};

const Fault kFaults[] = {
    {"TheEndOfASetIsNotAnElement", Standard::Cpp11, R"cpp(
#include <iostream>
#include <set>
int main() {
    std::set<int> s{1};
    std::cout << *s.end();
}
)cpp", DiagCode::InvalidPointer},
    {"PastTheEndOfAList", Standard::Cpp11, R"cpp(
#include <iostream>
#include <list>
int main() {
    std::list<int> l{1};
    auto it = l.end();
    ++it;
    std::cout << *it;
    ++it;
    std::cout << *it;
}
)cpp", DiagCode::InvalidPointer},
    {"TheFirstOfAnEmptyList", Standard::Cpp11, R"cpp(
#include <iostream>
#include <list>
int main() {
    std::list<int> l;
    std::cout << l.front();
}
)cpp", DiagCode::InvalidPointer},
    {"AnIteratorToAnElementThatWasErased", Standard::Cpp11, R"cpp(
#include <iostream>
#include <map>
int main() {
    std::map<int, int> m{{1, 2}, {3, 4}};
    auto it = m.begin();
    m.erase(it);
    std::cout << it->second;
}
)cpp", DiagCode::UseAfterFree},
    {"AnEmptyStackHasNoTop", Standard::Cpp11, R"cpp(
#include <iostream>
#include <stack>
int main() {
    std::stack<int> s;
    std::cout << s.top();
}
)cpp", DiagCode::OutOfBounds},
    {"AnEmptyQueueHasNothingToTake", Standard::Cpp11, R"cpp(
#include <queue>
int main() {
    std::queue<int> q;
    q.pop();
}
)cpp", DiagCode::OutOfBounds},
    {"AnEmptyPriorityQueueHasNothingToTake", Standard::Cpp11, R"cpp(
#include <queue>
int main() {
    std::priority_queue<int> q;
    q.pop();
}
)cpp", DiagCode::OutOfBounds},
    {"PastTheEndOfADeque", Standard::Cpp11, R"cpp(
#include <deque>
#include <iostream>
int main() {
    std::deque<int> d{1, 2};
    std::cout << d[2];
}
)cpp", DiagCode::OutOfBounds},
    {"AnEmptyDequeHasNoLast", Standard::Cpp11, R"cpp(
#include <deque>
int main() {
    std::deque<int> d;
    d.pop_back();
}
)cpp", DiagCode::OutOfBounds},
    {"ALetterPastTheEndOfAView", Standard::Cpp17, R"cpp(
#include <iostream>
#include <string_view>
int main() {
    std::string_view v = "hen";
    v.remove_suffix(1);
    std::cout << v[2];
}
)cpp", DiagCode::OutOfBounds},
    {"AViewOfATextThatIsGone", Standard::Cpp17, R"cpp(
#include <iostream>
#include <string>
#include <string_view>
std::string_view name() {
    std::string s = "Lola";
    return s;
}
int main() {
    std::string_view v = name();
    std::cout << v;
}
)cpp", DiagCode::UseAfterFree},
    {"AnUncaughtErrorOfANumber", Standard::Cpp11, R"cpp(
#include <string>
int main() {
    return std::stoi("hen");
}
)cpp", DiagCode::UncaughtException},
    {"ANumberThatDoesNotFit", Standard::Cpp11, R"cpp(
#include <string>
int main() {
    return std::stoi("99999999999");
}
)cpp", DiagCode::UncaughtException},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Containers, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Containers, Mistakes, testing::ValuesIn(kMistakes), row_name);
INSTANTIATE_TEST_SUITE_P(Containers, Faults, testing::ValuesIn(kFaults), row_name);
