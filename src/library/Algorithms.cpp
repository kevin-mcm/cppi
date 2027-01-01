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
    "all_of",
    "any_of",
    "count",
    "count_if",
    "fill",
    "find",
    "find_if",
    "find_if_not",
    "iota",
    "max_element",
    "min_element",
    "none_of",
    "reverse",
    "sort",
    "stable_sort",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- Algorithms on ranges given by pointers --------------------------------------

    template <class T>
    void sort(T* first, T* last) {
        for (T* i = first + 1; i < last; ++i) {
            T value = *i;
            T* j = i;
            while (j > first && value < *(j - 1)) {
                *j = *(j - 1);
                --j;
            }
            *j = value;
        }
    }
    template <class T, class Less>
    void sort(T* first, T* last, Less less) {
        for (T* i = first + 1; i < last; ++i) {
            T value = *i;
            T* j = i;
            while (j > first && less(value, *(j - 1))) {
                *j = *(j - 1);
                --j;
            }
            *j = value;
        }
    }
    template <class T>
    void reverse(T* first, T* last) {
        while (first < last) {
            --last;
            T t = *first;
            *first = *last;
            *last = t;
            ++first;
        }
    }
    template <class T>
    T* find(T* first, T* last, const T& value) {
        for (; first != last; ++first) {
            if (*first == value) {
                return first;
            }
        }
        return last;
    }
    template <class T>
    int count(T* first, T* last, const T& value) {
        int n = 0;
        for (; first != last; ++first) {
            if (*first == value) {
                ++n;
            }
        }
        return n;
    }
    template <class T, class A>
    A accumulate(const T* first, const T* last, A init) {
        for (; first != last; ++first) {
            init = init + *first;
        }
        return init;
    }

    template <class T>
    T* min_element(T* first, T* last) {
        T* best = first;
        for (; first != last; ++first) {
            if (*first < *best) {
                best = first;
            }
        }
        return best;
    }
    template <class T>
    T* max_element(T* first, T* last) {
        T* best = first;
        for (; first != last; ++first) {
            if (*best < *first) {
                best = first;
            }
        }
        return best;
    }
    template <class T>
    void fill(T* first, T* last, const T& value) {
        for (; first != last; ++first) {
            *first = value;
        }
    }
    template <class T, class Pred>
    int count_if(T* first, T* last, Pred pred) {
        int n = 0;
        for (; first != last; ++first) {
            if (pred(*first)) {
                ++n;
            }
        }
        return n;
    }
    template <class T, class Pred>
    T* find_if(T* first, T* last, Pred pred) {
        for (; first != last; ++first) {
            if (pred(*first)) {
                return first;
            }
        }
        return last;
    }
    template <class T, class Pred>
    T* find_if_not(T* first, T* last, Pred pred) {
        for (; first != last; ++first) {
            if (!pred(*first)) {
                return first;
            }
        }
        return last;
    }
    template <class T, class Pred>
    bool all_of(T* first, T* last, Pred pred) {
        return find_if_not(first, last, pred) == last;
    }
    template <class T, class Pred>
    bool any_of(T* first, T* last, Pred pred) {
        return find_if(first, last, pred) != last;
    }
    template <class T, class Pred>
    bool none_of(T* first, T* last, Pred pred) {
        return find_if(first, last, pred) == last;
    }
    template <class T, class Less>
    T* min_element(T* first, T* last, Less less) {
        T* best = first;
        for (; first != last; ++first) {
            if (less(*first, *best)) {
                best = first;
            }
        }
        return best;
    }
    template <class T, class Less>
    T* max_element(T* first, T* last, Less less) {
        T* best = first;
        for (; first != last; ++first) {
            if (less(*best, *first)) {
                best = first;
            }
        }
        return best;
    }
    // <numeric>: value, value + 1, value + 2...
    template <class T>
    void iota(T* first, T* last, T value) {
        for (; first != last; ++first) {
            *first = value;
            ++value;
        }
    }
    // std::sort is an insertion sort, which is already stable.
    template <class T>
    void stable_sort(T* first, T* last) {
        sort(first, last);
    }
    template <class T, class Less>
    void stable_sort(T* first, T* last, Less less) {
        sort(first, last, less);
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::algorithms() noexcept {
    return {LibraryPart::Topic::Algorithms, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
