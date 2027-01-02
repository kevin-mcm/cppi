/// @file Algorithms.cpp
/// @brief The part of the library about algorithms: std::sort, std::find, std::accumulate....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "accumulate",
    "adjacent_difference",
    "adjacent_find",
    "all_of",
    "any_of",
    "binary_search",
    "clamp",
    "copy",
    "copy_backward",
    "copy_if",
    "copy_n",
    "count",
    "count_if",
    "equal",
    "equal_range",
    "erase",
    "erase_if",
    "exclusive_scan",
    "fill",
    "fill_n",
    "find",
    "find_end",
    "find_first_of",
    "find_if",
    "find_if_not",
    "for_each",
    "for_each_n",
    "gcd",
    "generate",
    "generate_n",
    "includes",
    "inclusive_scan",
    "inner_product",
    "inplace_merge",
    "iota",
    "is_heap",
    "is_partitioned",
    "is_permutation",
    "is_sorted",
    "is_sorted_until",
    "iter_swap",
    "lcm",
    "lexicographical_compare",
    "lower_bound",
    "make_heap",
    "max_element",
    "merge",
    "midpoint",
    "min_element",
    "minmax",
    "minmax_element",
    "mismatch",
    "move_backward",
    "next_permutation",
    "none_of",
    "nth_element",
    "partial_sort",
    "partial_sum",
    "partition",
    "partition_point",
    "pop_heap",
    "prev_permutation",
    "push_heap",
    "reduce",
    "remove",
    "remove_copy",
    "remove_copy_if",
    "remove_if",
    "replace",
    "replace_if",
    "reverse",
    "reverse_copy",
    "rotate",
    "rotate_copy",
    "search",
    "set_difference",
    "set_intersection",
    "set_symmetric_difference",
    "set_union",
    "sort",
    "sort_heap",
    "stable_partition",
    "stable_sort",
    "swap_ranges",
    "transform",
    "transform_reduce",
    "unique",
    "upper_bound",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- Algorithms on ranges given by two iterators ------------------------------------------

    struct __less_than {
        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a < b;
        }
    };
    struct __equals {
        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a == b;
        }
    };
    struct __plus {
        template <class A, class B>
        auto operator()(const A& a, const B& b) const {
            return a + b;
        }
    };
    struct __minus {
        template <class A, class B>
        auto operator()(const A& a, const B& b) const {
            return a - b;
        }
    };
    struct __times {
        template <class A, class B>
        auto operator()(const A& a, const B& b) const {
            return a * b;
        }
    };

    template <class It, class Pred>
    It find_if(It first, It last, Pred pred) {
        for (; first != last; ++first) {
            if (pred(*first)) {
                return first;
            }
        }
        return last;
    }
    template <class It, class Pred>
    It find_if_not(It first, It last, Pred pred) {
        for (; first != last; ++first) {
            if (!pred(*first)) {
                return first;
            }
        }
        return last;
    }
    template <class It, class T>
    It find(It first, It last, const T& value) {
        for (; first != last; ++first) {
            if (*first == value) {
                return first;
            }
        }
        return last;
    }
    template <class It, class T>
    int count(It first, It last, const T& value) {
        int n = 0;
        for (; first != last; ++first) {
            if (*first == value) {
                ++n;
            }
        }
        return n;
    }
    template <class It, class Pred>
    int count_if(It first, It last, Pred pred) {
        int n = 0;
        for (; first != last; ++first) {
            if (pred(*first)) {
                ++n;
            }
        }
        return n;
    }
    template <class It, class Pred>
    bool all_of(It first, It last, Pred pred) {
        return find_if_not(first, last, pred) == last;
    }
    template <class It, class Pred>
    bool any_of(It first, It last, Pred pred) {
        return find_if(first, last, pred) != last;
    }
    template <class It, class Pred>
    bool none_of(It first, It last, Pred pred) {
        return find_if(first, last, pred) == last;
    }
    template <class It, class F>
    F for_each(It first, It last, F f) {
        for (; first != last; ++first) {
            f(*first);
        }
        return f;
    }
    template <class It, class F>
    It for_each_n(It first, int n, F f) {
        for (; n > 0; --n) {
            f(*first);
            ++first;
        }
        return first;
    }
    template <class It, class Same>
    It adjacent_find(It first, It last, Same same) {
        if (first == last) {
            return last;
        }
        for (It next = first; ++next != last; ++first) {
            if (same(*first, *next)) {
                return first;
            }
        }
        return last;
    }
    template <class It>
    It adjacent_find(It first, It last) {
        return adjacent_find(first, last, __equals());
    }
    template <class It, class Other, class Same>
    It find_first_of(It first, It last, Other begin, Other end, Same same) {
        for (; first != last; ++first) {
            for (Other i = begin; i != end; ++i) {
                if (same(*first, *i)) {
                    return first;
                }
            }
        }
        return last;
    }
    template <class It, class Other>
    It find_first_of(It first, It last, Other begin, Other end) {
        return find_first_of(first, last, begin, end, __equals());
    }

    // Two ranges. The second one ends where the first one does, unless its end is given too.
    template <class A, class B, class Same>
    pair<A, B> mismatch(A first, A last, B other, Same same) {
        while (first != last && same(*first, *other)) {
            ++first;
            ++other;
        }
        return pair<A, B>(first, other);
    }
    template <class A, class B>
    pair<A, B> mismatch(A first, A last, B other) {
        return mismatch(first, last, other, __equals());
    }
    template <class A, class B, class Same>
    pair<A, B> mismatch(A first, A last, B other, B end, Same same) {
        while (first != last && other != end && same(*first, *other)) {
            ++first;
            ++other;
        }
        return pair<A, B>(first, other);
    }
    template <class A, class B>
        requires __iterates<B>
    pair<A, B> mismatch(A first, A last, B other, B end) {
        return mismatch(first, last, other, end, __equals());
    }
    template <class A, class B, class Same>
    bool equal(A first, A last, B other, Same same) {
        return mismatch(first, last, other, same).first == last;
    }
    template <class A, class B>
    bool equal(A first, A last, B other) {
        return mismatch(first, last, other, __equals()).first == last;
    }
    template <class A, class B, class Same>
    bool equal(A first, A last, B other, B end, Same same) {
        pair<A, B> at = mismatch(first, last, other, end, same);
        return at.first == last && at.second == end;
    }
    template <class A, class B>
        requires __iterates<B>
    bool equal(A first, A last, B other, B end) {
        return equal(first, last, other, end, __equals());
    }
    template <class A, class B, class Less>
    bool lexicographical_compare(A first, A last, B other, B end, Less less) {
        for (; first != last && other != end; ++first) {
            if (less(*first, *other)) {
                return true;
            }
            if (less(*other, *first)) {
                return false;
            }
            ++other;
        }
        return first == last && other != end;
    }
    template <class A, class B>
    bool lexicographical_compare(A first, A last, B other, B end) {
        return lexicographical_compare(first, last, other, end, __less_than());
    }
    template <class A, class B, class Same>
    A search(A first, A last, B begin, B end, Same same) {
        for (;; ++first) {
            A i = first;
            for (B j = begin;; ++j) {
                if (j == end) {
                    return first;
                }
                if (i == last) {
                    return last;
                }
                if (!same(*i, *j)) {
                    break;
                }
                ++i;
            }
        }
    }
    template <class A, class B>
    A search(A first, A last, B begin, B end) {
        return search(first, last, begin, end, __equals());
    }
    template <class A, class B>
    A find_end(A first, A last, B begin, B end) {
        if (begin == end) {
            return last;
        }
        A found = last;
        for (A at = search(first, last, begin, end); at != last; at = search(++at, last, begin, end)) {
            found = at;
        }
        return found;
    }
    template <class A, class B>
    bool is_permutation(A first, A last, B other) {
        B end = __ahead(other, __steps(first, last));
        for (A i = first; i != last; ++i) {
            if (count(first, last, *i) != count(other, end, *i)) {
                return false;
            }
        }
        return true;
    }
    template <class A, class B>
    bool is_permutation(A first, A last, B other, B end) {
        return __steps(first, last) == __steps(other, end) && is_permutation(first, last, other);
    }

    // --- Copy and change ---

    template <class It, class Out>
    Out copy(It first, It last, Out out) {
        for (; first != last; ++first) {
            *out = *first;
            ++out;
        }
        return out;
    }
    template <class It, class Out, class Pred>
    Out copy_if(It first, It last, Out out, Pred pred) {
        for (; first != last; ++first) {
            if (pred(*first)) {
                *out = *first;
                ++out;
            }
        }
        return out;
    }
    template <class It, class Out>
    Out copy_n(It first, int n, Out out) {
        for (; n > 0; --n) {
            *out = *first;
            ++out;
            ++first;
        }
        return out;
    }
    template <class It, class Out>
    Out copy_backward(It first, It last, Out out) {
        while (first != last) {
            *--out = *--last;
        }
        return out;
    }
    template <class It, class Out>
    Out move_backward(It first, It last, Out out) {
        while (first != last) {
            *--out = move(*--last);
        }
        return out;
    }
    template <class It, class Out, class F>
    Out transform(It first, It last, Out out, F f) {
        for (; first != last; ++first) {
            *out = f(*first);
            ++out;
        }
        return out;
    }
    template <class A, class B, class Out, class F>
    Out transform(A first, A last, B other, Out out, F f) {
        for (; first != last; ++first) {
            *out = f(*first, *other);
            ++out;
            ++other;
        }
        return out;
    }
    template <class It, class T>
    void fill(It first, It last, const T& value) {
        for (; first != last; ++first) {
            *first = value;
        }
    }
    template <class Out, class T>
    Out fill_n(Out out, int n, const T& value) {
        for (; n > 0; --n) {
            *out = value;
            ++out;
        }
        return out;
    }
    template <class It, class F>
    void generate(It first, It last, F f) {
        for (; first != last; ++first) {
            *first = f();
        }
    }
    template <class Out, class F>
    Out generate_n(Out out, int n, F f) {
        for (; n > 0; --n) {
            *out = f();
            ++out;
        }
        return out;
    }
    template <class It, class Pred, class T>
    void replace_if(It first, It last, Pred pred, const T& value) {
        for (; first != last; ++first) {
            if (pred(*first)) {
                *first = value;
            }
        }
    }
    template <class It, class T>
    void replace(It first, It last, const T& old, const T& value) {
        for (; first != last; ++first) {
            if (*first == old) {
                *first = value;
            }
        }
    }
    // What is removed stays after the end that they give, as in C++: `v.erase(that end, v.end())` takes it out.
    template <class It, class Pred>
    It remove_if(It first, It last, Pred pred) {
        first = find_if(first, last, pred);
        if (first == last) {
            return first;
        }
        for (It i = first; ++i != last;) {
            if (!pred(*i)) {
                *first = move(*i);
                ++first;
            }
        }
        return first;
    }
    template <class It, class T>
    It remove(It first, It last, const T& value) {
        return remove_if(first, last, [&](const auto& x) { return x == value; });
    }
    template <class It, class Out, class Pred>
    Out remove_copy_if(It first, It last, Out out, Pred pred) {
        return copy_if(first, last, out, [&](const auto& x) { return !pred(x); });
    }
    template <class It, class Out, class T>
    Out remove_copy(It first, It last, Out out, const T& value) {
        return copy_if(first, last, out, [&](const auto& x) { return !(x == value); });
    }
    template <class It, class Same>
    It unique(It first, It last, Same same) {
        if (first == last) {
            return last;
        }
        for (It i = first; ++i != last;) {
            if (!same(*first, *i)) {
                *++first = move(*i);
            }
        }
        return ++first;
    }
    template <class It>
    It unique(It first, It last) {
        return unique(first, last, __equals());
    }
    template <class C, class Pred>
    int erase_if(C& c, Pred pred) {
        int before = c.size();
        if constexpr (requires { c.end() - c.begin(); }) {
            c.erase(remove_if(c.begin(), c.end(), pred), c.end());
        } else {
            for (auto i = c.begin(); i != c.end();) {
                if (pred(*i)) {
                    i = c.erase(i);
                } else {
                    ++i;
                }
            }
        }
        return before - c.size();
    }
    template <class C, class T>
    int erase(C& c, const T& value) {
        return erase_if(c, [&](const auto& x) { return x == value; });
    }

    // --- Move from one place to another ---

    template <class A, class B>
    void iter_swap(A a, B b) {
        swap(*a, *b);
    }
    template <class A, class B>
    B swap_ranges(A first, A last, B other) {
        for (; first != last; ++first) {
            swap(*first, *other);
            ++other;
        }
        return other;
    }
    template <class It>
    void reverse(It first, It last) {
        while (first != last && first != --last) {
            swap(*first, *last);
            ++first;
        }
    }
    template <class It, class Out>
    Out reverse_copy(It first, It last, Out out) {
        while (first != last) {
            *out = *--last;
            ++out;
        }
        return out;
    }
    template <class It>
    It rotate(It first, It middle, It last) {
        if (first == middle) {
            return last;
        }
        if (middle == last) {
            return first;
        }
        reverse(first, middle);
        reverse(middle, last);
        while (first != middle && middle != last) {
            --last;
            swap(*first, *last);
            ++first;
        }
        if (first == middle) {
            reverse(middle, last);
            return last;
        }
        reverse(first, middle);
        return first;
    }
    template <class It, class Out>
    Out rotate_copy(It first, It middle, It last, Out out) {
        return copy(first, middle, copy(middle, last, out));
    }
    template <class It, class Pred>
    bool is_partitioned(It first, It last, Pred pred) {
        return none_of(find_if_not(first, last, pred), last, pred);
    }
    template <class It, class Pred>
    It partition(It first, It last, Pred pred) {
        for (;; ++first) {
            for (;; ++first) {
                if (first == last) {
                    return first;
                }
                if (!pred(*first)) {
                    break;
                }
            }
            do {
                if (first == --last) {
                    return first;
                }
            } while (!pred(*last));
            swap(*first, *last);
        }
    }
    template <class It, class Pred>
    It stable_partition(It first, It last, Pred pred) {
        vector<__element<It>> rest;
        It out = first;
        for (; first != last; ++first) {
            if (pred(*first)) {
                if (out != first) {
                    *out = move(*first);
                }
                ++out;
            } else {
                rest.push_back(move(*first));
            }
        }
        move(rest.begin(), rest.end(), out);
        return out;
    }

    // --- Order ---

    template <class It, class Less>
    void __insertion_sort(It first, It last, Less& less) {
        if (first == last) {
            return;
        }
        for (It i = first; ++i != last;) {
            __element<It> value = move(*i);
            It hole = i;
            while (hole != first) {
                It before = hole;
                --before;
                if (!less(value, *before)) {
                    break;
                }
                *hole = move(*before);
                hole = before;
            }
            *hole = move(value);
        }
    }
    // Puts together the first `half` elements and the others, both in order already. The first ones make room in `spare`.
    template <class It, class T, class Less>
    void __merge(It first, int half, int n, vector<T>& spare, Less& less) {
        if (half == 0 || half == n || !less(first[half], first[half - 1])) {
            return;
        }
        spare.clear();
        for (int i = 0; i < half; ++i) {
            spare.push_back(move(first[i]));
        }
        int a = 0;
        int out = 0;
        for (int b = half; a < half && b < n; ++out) {
            if (less(first[b], spare[a])) {
                first[out] = move(first[b]);
                ++b;
            } else {
                first[out] = move(spare[a]);
                ++a;
            }
        }
        for (; a < half; ++a) {
            first[out] = move(spare[a]);
            ++out;
        }
    }
    template <class It, class T, class Less>
    void __merge_sort(It first, int n, vector<T>& spare, Less& less) {
        if (n <= 8) {
            __insertion_sort(first, first + n, less);
            return;
        }
        int half = n / 2;
        __merge_sort(first, half, spare, less);
        __merge_sort(first + half, n - half, spare, less);
        __merge(first, half, n, spare, less);
    }
    // It is stable too: elements that are equal stay in the same order.
    template <random_access_iterator It, class Less>
    void sort(It first, It last, Less less) {
        vector<__element<It>> spare;
        __merge_sort(first, last - first, spare, less);
    }
    template <random_access_iterator It>
    void sort(It first, It last) {
        sort(first, last, __less_than());
    }
    template <class It, class Less>
    void stable_sort(It first, It last, Less less) {
        sort(first, last, less);
    }
    template <class It>
    void stable_sort(It first, It last) {
        sort(first, last, __less_than());
    }
    template <class It, class Less>
    void partial_sort(It first, It, It last, Less less) {
        sort(first, last, less);
    }
    template <class It>
    void partial_sort(It first, It, It last) {
        sort(first, last, __less_than());
    }
    template <class It, class Less>
    void nth_element(It first, It, It last, Less less) {
        sort(first, last, less);
    }
    template <class It>
    void nth_element(It first, It, It last) {
        sort(first, last, __less_than());
    }
    template <class It, class Less>
    void inplace_merge(It first, It middle, It last, Less less) {
        vector<__element<It>> spare;
        __merge(first, middle - first, last - first, spare, less);
    }
    template <class It>
    void inplace_merge(It first, It middle, It last) {
        inplace_merge(first, middle, last, __less_than());
    }
    template <class It, class Less>
    It is_sorted_until(It first, It last, Less less) {
        if (first == last) {
            return last;
        }
        for (It next = first; ++next != last; ++first) {
            if (less(*next, *first)) {
                return next;
            }
        }
        return last;
    }
    template <class It>
    It is_sorted_until(It first, It last) {
        return is_sorted_until(first, last, __less_than());
    }
    template <class It, class Less>
    bool is_sorted(It first, It last, Less less) {
        return is_sorted_until(first, last, less) == last;
    }
    template <class It>
    bool is_sorted(It first, It last) {
        return is_sorted_until(first, last, __less_than()) == last;
    }

    // --- Ranges in order ---

    template <class It, class Pred>
    It partition_point(It first, It last, Pred pred) {
        int n = __steps(first, last);
        while (n > 0) {
            int half = n / 2;
            It middle = __ahead(first, half);
            if (pred(*middle)) {
                first = ++middle;
                n -= half + 1;
            } else {
                n = half;
            }
        }
        return first;
    }
    template <class It, class T, class Less>
    It lower_bound(It first, It last, const T& value, Less less) {
        return partition_point(first, last, [&](const auto& x) { return less(x, value); });
    }
    template <class It, class T>
    It lower_bound(It first, It last, const T& value) {
        return partition_point(first, last, [&](const auto& x) { return x < value; });
    }
    template <class It, class T, class Less>
    It upper_bound(It first, It last, const T& value, Less less) {
        return partition_point(first, last, [&](const auto& x) { return !less(value, x); });
    }
    template <class It, class T>
    It upper_bound(It first, It last, const T& value) {
        return partition_point(first, last, [&](const auto& x) { return !(value < x); });
    }
    template <class It, class T, class Less>
    pair<It, It> equal_range(It first, It last, const T& value, Less less) {
        return pair<It, It>(lower_bound(first, last, value, less), upper_bound(first, last, value, less));
    }
    template <class It, class T>
    pair<It, It> equal_range(It first, It last, const T& value) {
        return equal_range(first, last, value, __less_than());
    }
    template <class It, class T, class Less>
    bool binary_search(It first, It last, const T& value, Less less) {
        first = lower_bound(first, last, value, less);
        return first != last && !less(value, *first);
    }
    template <class It, class T>
    bool binary_search(It first, It last, const T& value) {
        return binary_search(first, last, value, __less_than());
    }
    // What merge() and the operations on sets share: which elements go to `out`.
    template <class A, class B, class Out, class Less>
    Out __combine(A a, A a_end, B b, B b_end, Out out, Less& less, bool only_a, bool both, bool only_b) {
        while (a != a_end || b != b_end) {
            if (b == b_end || (a != a_end && less(*a, *b))) {
                if (only_a) {
                    *out = *a;
                    ++out;
                }
                ++a;
            } else if (a == a_end || less(*b, *a)) {
                if (only_b) {
                    *out = *b;
                    ++out;
                }
                ++b;
            } else {
                if (both) {
                    *out = *a;
                    ++out;
                }
                ++a;
                ++b;
            }
        }
        return out;
    }
    template <class A, class B, class Out, class Less>
    Out merge(A a, A a_end, B b, B b_end, Out out, Less less) {
        while (a != a_end || b != b_end) {
            if (b == b_end || (a != a_end && !less(*b, *a))) {
                *out = *a;
                ++a;
            } else {
                *out = *b;
                ++b;
            }
            ++out;
        }
        return out;
    }
    template <class A, class B, class Out>
    Out merge(A a, A a_end, B b, B b_end, Out out) {
        return merge(a, a_end, b, b_end, out, __less_than());
    }
    template <class A, class B, class Out, class Less>
    Out set_union(A a, A a_end, B b, B b_end, Out out, Less less) {
        return __combine(a, a_end, b, b_end, out, less, true, true, true);
    }
    template <class A, class B, class Out>
    Out set_union(A a, A a_end, B b, B b_end, Out out) {
        return set_union(a, a_end, b, b_end, out, __less_than());
    }
    template <class A, class B, class Out, class Less>
    Out set_intersection(A a, A a_end, B b, B b_end, Out out, Less less) {
        return __combine(a, a_end, b, b_end, out, less, false, true, false);
    }
    template <class A, class B, class Out>
    Out set_intersection(A a, A a_end, B b, B b_end, Out out) {
        return set_intersection(a, a_end, b, b_end, out, __less_than());
    }
    template <class A, class B, class Out, class Less>
    Out set_difference(A a, A a_end, B b, B b_end, Out out, Less less) {
        return __combine(a, a_end, b, b_end, out, less, true, false, false);
    }
    template <class A, class B, class Out>
    Out set_difference(A a, A a_end, B b, B b_end, Out out) {
        return set_difference(a, a_end, b, b_end, out, __less_than());
    }
    template <class A, class B, class Out, class Less>
    Out set_symmetric_difference(A a, A a_end, B b, B b_end, Out out, Less less) {
        return __combine(a, a_end, b, b_end, out, less, true, false, true);
    }
    template <class A, class B, class Out>
    Out set_symmetric_difference(A a, A a_end, B b, B b_end, Out out) {
        return set_symmetric_difference(a, a_end, b, b_end, out, __less_than());
    }
    template <class A, class B, class Less>
    bool includes(A a, A a_end, B b, B b_end, Less less) {
        for (; b != b_end; ++a) {
            if (a == a_end || less(*b, *a)) {
                return false;
            }
            if (!less(*a, *b)) {
                ++b;
            }
        }
        return true;
    }
    template <class A, class B>
    bool includes(A a, A a_end, B b, B b_end) {
        return includes(a, a_end, b, b_end, __less_than());
    }

    // --- Heaps: each element is not less than the two after it, 2i + 1 and 2i + 2 ---

    template <class It, class T, class Less>
    void __heap_up(It first, int hole, int top, T value, Less& less) {
        while (hole > top && less(first[(hole - 1) / 2], value)) {
            first[hole] = move(first[(hole - 1) / 2]);
            hole = (hole - 1) / 2;
        }
        first[hole] = move(value);
    }
    template <class It, class T, class Less>
    void __heap_down(It first, int hole, int n, T value, Less& less) {
        int top = hole;
        for (int child = 2 * hole + 2; child <= n; child = 2 * hole + 2) {
            if (child == n || less(first[child], first[child - 1])) {
                --child;
            }
            first[hole] = move(first[child]);
            hole = child;
        }
        __heap_up(first, hole, top, move(value), less);
    }
    template <class It, class Less>
    void push_heap(It first, It last, Less less) {
        int n = last - first;
        __heap_up(first, n - 1, 0, __element<It>(move(first[n - 1])), less);
    }
    template <class It>
    void push_heap(It first, It last) {
        push_heap(first, last, __less_than());
    }
    template <class It, class Less>
    void pop_heap(It first, It last, Less less) {
        int n = last - first - 1;
        if (n > 0) {
            __element<It> value = move(first[n]);
            first[n] = move(first[0]);
            __heap_down(first, 0, n, move(value), less);
        }
    }
    template <class It>
    void pop_heap(It first, It last) {
        pop_heap(first, last, __less_than());
    }
    template <class It, class Less>
    void make_heap(It first, It last, Less less) {
        int n = last - first;
        for (int i = n / 2 - 1; i >= 0; --i) {
            __heap_down(first, i, n, __element<It>(move(first[i])), less);
        }
    }
    template <class It>
    void make_heap(It first, It last) {
        make_heap(first, last, __less_than());
    }
    template <class It, class Less>
    void sort_heap(It first, It last, Less less) {
        for (; last - first > 1; --last) {
            pop_heap(first, last, less);
        }
    }
    template <class It>
    void sort_heap(It first, It last) {
        sort_heap(first, last, __less_than());
    }
    template <class It, class Less>
    bool is_heap(It first, It last, Less less) {
        for (int i = 1; i < last - first; ++i) {
            if (less(first[(i - 1) / 2], first[i])) {
                return false;
            }
        }
        return true;
    }
    template <class It>
    bool is_heap(It first, It last) {
        return is_heap(first, last, __less_than());
    }

    // --- The smallest and the largest ---

    template <class It, class Less>
    It min_element(It first, It last, Less less) {
        It best = first;
        if (first != last) {
            while (++first != last) {
                if (less(*first, *best)) {
                    best = first;
                }
            }
        }
        return best;
    }
    template <class It>
    It min_element(It first, It last) {
        return min_element(first, last, __less_than());
    }
    template <class It, class Less>
    It max_element(It first, It last, Less less) {
        It best = first;
        if (first != last) {
            while (++first != last) {
                if (less(*best, *first)) {
                    best = first;
                }
            }
        }
        return best;
    }
    template <class It>
    It max_element(It first, It last) {
        return max_element(first, last, __less_than());
    }
    // The first one of the smallest and the last one of the largest.
    template <class It, class Less>
    pair<It, It> minmax_element(It first, It last, Less less) {
        pair<It, It> out(first, first);
        for (; first != last; ++first) {
            if (less(*first, *out.first)) {
                out.first = first;
            }
            if (!less(*first, *out.second)) {
                out.second = first;
            }
        }
        return out;
    }
    template <class It>
    pair<It, It> minmax_element(It first, It last) {
        return minmax_element(first, last, __less_than());
    }
    template <class T, class Less>
    pair<T, T> minmax(const T& a, const T& b, Less less) {
        return less(b, a) ? pair<T, T>(b, a) : pair<T, T>(a, b);
    }
    template <class T>
    pair<T, T> minmax(const T& a, const T& b) {
        return minmax(a, b, __less_than());
    }
    template <class T>
    pair<T, T> minmax(initializer_list<T> list) {
        return pair<T, T>(*min_element(list.begin(), list.end()), *max_element(list.begin(), list.end()));
    }
    template <class T, class Less>
    constexpr const T& clamp(const T& value, const T& low, const T& high, Less less) {
        return less(value, low) ? low : less(high, value) ? high : value;
    }
    template <class T>
    constexpr const T& clamp(const T& value, const T& low, const T& high) {
        return value < low ? low : high < value ? high : value;
    }

    // --- Permutations ---

    template <class It, class Less>
    bool next_permutation(It first, It last, Less less) {
        if (first == last) {
            return false;
        }
        It i = last;
        for (--i; i != first;) {
            It next = i;
            if (less(*--i, *next)) {
                It other = last;
                while (!less(*i, *--other)) {
                }
                swap(*i, *other);
                reverse(next, last);
                return true;
            }
        }
        reverse(first, last);
        return false;
    }
    template <class It>
    bool next_permutation(It first, It last) {
        return next_permutation(first, last, __less_than());
    }
    template <class It, class Less>
    bool prev_permutation(It first, It last, Less less) {
        return next_permutation(first, last, [&](const auto& a, const auto& b) { return less(b, a); });
    }
    template <class It>
    bool prev_permutation(It first, It last) {
        return prev_permutation(first, last, __less_than());
    }

    // --- <numeric> ---

    // value, value + 1, value + 2...
    template <class It, class T>
    void iota(It first, It last, T value) {
        for (; first != last; ++first) {
            *first = value;
            ++value;
        }
    }
    template <class It, class T, class F>
    T accumulate(It first, It last, T init, F f) {
        for (; first != last; ++first) {
            init = f(move(init), *first);
        }
        return init;
    }
    template <class It, class T>
    T accumulate(It first, It last, T init) {
        for (; first != last; ++first) {
            init = move(init) + *first;
        }
        return init;
    }
    template <class It, class T, class F>
    T reduce(It first, It last, T init, F f) {
        return accumulate(first, last, move(init), f);
    }
    template <class It, class T>
    T reduce(It first, It last, T init) {
        return accumulate(first, last, move(init));
    }
    template <class It>
    __element<It> reduce(It first, It last) {
        return accumulate(first, last, __element<It>());
    }
    template <class A, class B, class T, class Add, class Times>
    T inner_product(A first, A last, B other, T init, Add add, Times times) {
        for (; first != last; ++first) {
            init = add(move(init), times(*first, *other));
            ++other;
        }
        return init;
    }
    template <class A, class B, class T>
    T inner_product(A first, A last, B other, T init) {
        return inner_product(first, last, other, move(init), __plus(), __times());
    }
    template <class A, class B, class T, class Add, class Times>
    T transform_reduce(A first, A last, B other, T init, Add add, Times times) {
        return inner_product(first, last, other, move(init), add, times);
    }
    template <class A, class B, class T>
    T transform_reduce(A first, A last, B other, T init) {
        return inner_product(first, last, other, move(init), __plus(), __times());
    }
    template <class It, class T, class Add, class F>
    T transform_reduce(It first, It last, T init, Add add, F f) {
        for (; first != last; ++first) {
            init = add(move(init), f(*first));
        }
        return init;
    }
    template <class It, class Out, class F>
    Out partial_sum(It first, It last, Out out, F f) {
        if (first == last) {
            return out;
        }
        __element<It> sum = *first;
        *out = sum;
        ++out;
        while (++first != last) {
            sum = f(move(sum), *first);
            *out = sum;
            ++out;
        }
        return out;
    }
    template <class It, class Out>
    Out partial_sum(It first, It last, Out out) {
        return partial_sum(first, last, out, __plus());
    }
    template <class It, class Out, class F>
    Out inclusive_scan(It first, It last, Out out, F f) {
        return partial_sum(first, last, out, f);
    }
    template <class It, class Out>
    Out inclusive_scan(It first, It last, Out out) {
        return partial_sum(first, last, out, __plus());
    }
    template <class It, class Out, class T, class F>
    Out exclusive_scan(It first, It last, Out out, T init, F f) {
        for (; first != last; ++first) {
            T next = f(init, *first);
            *out = move(init);
            init = move(next);
            ++out;
        }
        return out;
    }
    template <class It, class Out, class T>
    Out exclusive_scan(It first, It last, Out out, T init) {
        return exclusive_scan(first, last, out, move(init), __plus());
    }
    template <class It, class Out, class F>
    Out adjacent_difference(It first, It last, Out out, F f) {
        if (first == last) {
            return out;
        }
        __element<It> before = *first;
        *out = before;
        ++out;
        while (++first != last) {
            __element<It> value = *first;
            *out = f(value, before);
            before = move(value);
            ++out;
        }
        return out;
    }
    template <class It, class Out>
    Out adjacent_difference(It first, It last, Out out) {
        return adjacent_difference(first, last, out, __minus());
    }
    template <class A, class B, class R = decltype(declval<A>() + declval<B>())>
    constexpr R gcd(A a, B b) {
        R x = a < 0 ? -a : a;
        R y = b < 0 ? -b : b;
        while (y != 0) {
            R rest = x % y;
            x = y;
            y = rest;
        }
        return x;
    }
    template <class A, class B, class R = decltype(declval<A>() + declval<B>())>
    constexpr R lcm(A a, B b) {
        if (a == 0 || b == 0) {
            return 0;
        }
        R x = a / gcd(a, b) * b;
        return x < 0 ? -x : x;
    }
    template <class T>
    constexpr T midpoint(T a, T b) {
        return a + (b - a) / 2;
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::algorithms() noexcept {
    return {LibraryPart::Topic::Algorithms, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
