/// @file IteratorsTest.cpp
/// @brief Loops over the classes that have iterators of their own.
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
    {"LoopOverAListMadeByHand", Standard::Cpp11, Feature::Nullptr, R"cpp(
struct Node {
    int value;
    Node* next;
};
class Walk {
public:
    explicit Walk(Node* at) : at_(at) {}
    int& operator*() const { return at_->value; }
    Walk& operator++() {
        at_ = at_->next;
        return *this;
    }
    bool operator!=(const Walk& other) const { return at_ != other.at_; }

private:
    Node* at_;
};
class List {
public:
    List() : first_(nullptr) {}
    ~List() {
        while (first_ != nullptr) {
            Node* next = first_->next;
            delete first_;
            first_ = next;
        }
    }
    List(const List&) = delete;
    List& operator=(const List&) = delete;
    void add(int v) { first_ = new Node{v, first_}; }
    Walk begin() const { return Walk(first_); }
    Walk end() const { return Walk(nullptr); }

private:
    Node* first_;
};
int main() {
    List list;
    for (int i = 1; i <= 4; ++i) list.add(i);
    for (int& x : list) x *= 10;
    int sum = 0;
    for (int x : list) {
        if (x == 20) continue;
        sum += x;
        std::cout << x << ' ';
    }
    std::cout << sum << '\n';
    for (auto x : list) {
        if (x < 40) break;
        std::cout << x << '\n';
    }
}
)cpp", "40 30 10 80\n40\n"},
    {"LoopOverNumbersThatAreNotStored", Standard::Cpp11, Feature::InitializerLists, R"cpp(
struct Numbers {
    int from, to;
    struct Iterator {
        int at;
        int operator*() const { return at; }
        void operator++() { ++at; }
        bool operator!=(Iterator other) const { return at != other.at; }
    };
    Iterator begin() const { return Iterator{from}; }
    Iterator end() const { return Iterator{to}; }
};
int main() {
    int total = 0;
    for (int i : Numbers{1, 4}) {
        for (int j : Numbers{0, i}) total += i * j;
    }
    std::cout << total << '\n';
    for (const int& i : Numbers{7, 9}) std::cout << i;
    std::cout << '\n';
}
)cpp", "11\n78\n"},
    {"IteratorsWithEqualityAlone", Standard::Cpp20, Feature::ThreeWayComparison, R"cpp(
struct Numbers {
    int to;
    struct Iterator {
        int at;
        int operator*() const { return at; }
        Iterator& operator++() {
            ++at;
            return *this;
        }
        bool operator==(const Iterator&) const = default;
    };
    Iterator begin() const { return {0}; }
    Iterator end() const { return {to}; }
};
int main() {
    for (int i : Numbers{3}) std::cout << i;
    std::cout << '\n';
}
)cpp", "012\n"},
    {"AnEndOfAnotherType", Standard::Cpp17, std::nullopt, R"cpp(
struct End {};
struct Countdown {
    int at;
    int operator*() const { return at; }
    Countdown& operator++() {
        --at;
        return *this;
    }
    bool operator!=(End) const { return at > 0; }
    Countdown begin() const { return *this; }
    End end() const { return {}; }
};
int main() {
    for (int i : Countdown{3}) std::cout << i;
    std::cout << '\n';
}
)cpp", "321\n"},
    {"BeginAndEndOutsideTheClass", Standard::Cpp11, Feature::InitializerLists, R"cpp(
namespace farm {
struct Herd {
    int ages[3];
};
int* begin(Herd& h) {
    return h.ages;
}
int* end(Herd& h) {
    return h.ages + 3;
}
struct Walk {
    const int* at;
    int operator*() const { return *at * 2; }
    Walk& operator++() {
        ++at;
        return *this;
    }
    bool operator!=(const Walk& o) const { return at != o.at; }
};
struct Pen {
    int ages[2];
};
Walk begin(const Pen& p) {
    return Walk{p.ages};
}
Walk end(const Pen& p) {
    return Walk{p.ages + 2};
}
}  // namespace farm
int main() {
    farm::Herd h = {{1, 2, 3}};
    for (int& a : h) ++a;
    for (int a : h) std::cout << a;
    farm::Pen p = {{4, 5}};
    for (int a : p) std::cout << ' ' << a;
    std::cout << '\n';
}
)cpp", "234 8 10\n"},
    {"ObjectsMadeByEachStep", Standard::Cpp11, Feature::InitializerLists, R"cpp(
struct Loud {
    int n;
    explicit Loud(int n) : n(n) { std::cout << '+' << n; }
    Loud(const Loud& o) : n(o.n) { std::cout << 'c' << n; }
    ~Loud() { std::cout << '-' << n; }
};
struct Two {
    struct It {
        int at;
        Loud operator*() const { return Loud(at); }
        It& operator++() {
            ++at;
            return *this;
        }
        bool operator!=(const It& o) const { return at != o.at; }
    };
    It begin() { return It{0}; }
    It end() { return It{2}; }
};
int main() {
    Two t;
    for (Loud x : t) std::cout << '(' << x.n << ')';
    std::cout << '\n';
    for (const Loud& x : t) {
        std::cout << '[' << x.n << ']';
        if (x.n == 0) continue;
    }
    std::cout << '\n';
    for (const auto& x : t) {
        std::cout << x.n;
        break;
    }
    std::cout << '\n';
}
)cpp", "+0(0)-0+1(1)-1\n+0[0]-0+1[1]-1\n+00-0\n"},
    {"IteratorsThatOwnSomething", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <string>
struct Words {
    struct It {
        std::string now;
        int left;
        const std::string& operator*() const { return now; }
        It& operator++() {
            now += 'x';
            --left;
            return *this;
        }
        bool operator!=(const It& o) const { return left != o.left; }
    };
    It begin() const { return It{"a", 3}; }
    It end() const { return It{"", 0}; }
};
int main() {
    for (const std::string& w : Words()) std::cout << w << ' ';
    for (auto w : Words{}) {
        w += '!';
        std::cout << w;
    }
    std::cout << '\n';
}
)cpp", "a ax axx a!ax!axx!\n"},
    {"ALoopInsideATemplate", Standard::Cpp11, Feature::InitializerLists, R"cpp(
#include <vector>
struct Numbers {
    int to;
    struct It {
        int at;
        int operator*() const { return at; }
        It& operator++() {
            ++at;
            return *this;
        }
        bool operator!=(const It& o) const { return at != o.at; }
    };
    It begin() const { return It{0}; }
    It end() const { return It{to}; }
};
template <class Range>
int total(const Range& r) {
    int sum = 0;
    for (const auto& x : r) sum += x;
    return sum;
}
int main() {
    std::vector<int> v{5, 6};
    int a[] = {1, 2};
    std::cout << total(Numbers{4}) << ' ' << total(v) << ' ' << total(a) << '\n';
}
)cpp", "6 11 3\n"},
};

const Mistake kMistakes[] = {
    {"AnIteratorThatCannotBeCompared", Standard::Cpp11, R"cpp(
struct N {
    struct It {
        int at;
        int operator*() const { return at; }
        It& operator++() {
            ++at;
            return *this;
        }
    };
    It begin() const { return It{0}; }
    It end() const { return It{3}; }
};
int main() {
    for (int i : N()) std::cout << i;
}
)cpp", DiagCode::NoOperator},
    {"AnIteratorThatDoesNotAdvance", Standard::Cpp11, R"cpp(
struct N {
    struct It {
        int at;
        int operator*() const { return at; }
        bool operator!=(const It& o) const { return at != o.at; }
    };
    It begin() const { return It{0}; }
    It end() const { return It{3}; }
};
int main() {
    for (int i : N()) std::cout << i;
}
)cpp", DiagCode::NoOperator},
    {"AnIteratorThatGivesNothing", Standard::Cpp11, R"cpp(
struct N {
    struct It {
        int at;
        It& operator++() {
            ++at;
            return *this;
        }
        bool operator!=(const It& o) const { return at != o.at; }
    };
    It begin() const { return It{0}; }
    It end() const { return It{3}; }
};
int main() {
    for (int i : N()) std::cout << i;
}
)cpp", DiagCode::NoOperator},
    {"AClassWithoutEnd", Standard::Cpp11, R"cpp(
struct N {
    int* begin() { return nullptr; }
};
int main() {
    N n;
    for (int i : n) std::cout << i;
}
)cpp", DiagCode::UnknownFunction},
    {"AClassThatIsNotARange", Standard::Cpp11, R"cpp(
struct N {
    int a;
};
int main() {
    N n;
    for (int i : n) std::cout << i;
}
)cpp", DiagCode::UnknownFunction},
    {"ChangeWhatAConstIteratorGives", Standard::Cpp11, R"cpp(
struct N {
    int a[2];
    struct It {
        const int* at;
        const int& operator*() const { return *at; }
        It& operator++() {
            ++at;
            return *this;
        }
        bool operator!=(const It& o) const { return at != o.at; }
    };
    It begin() const { return It{a}; }
    It end() const { return It{a + 2}; }
};
int main() {
    N n = {{1, 2}};
    for (int& i : n) i = 3;
}
)cpp", DiagCode::ReferenceNeedsLvalue},
};
// clang-format on

}  // namespace

INSTANTIATE_TEST_SUITE_P(Iterators, Samples, testing::ValuesIn(kSamples), row_name);
INSTANTIATE_TEST_SUITE_P(Iterators, Mistakes, testing::ValuesIn(kMistakes), row_name);
