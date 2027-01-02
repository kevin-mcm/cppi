/// @file Operators.cpp
/// @brief The part of the library about operators as objects: std::plus, std::logical_not....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "bit_and",
    "bit_or",
    "bit_xor",
    "divides",
    "greater_equal",
    "less_equal",
    "logical_and",
    "logical_not",
    "logical_or",
    "minus",
    "modulus",
    "multiplies",
    "negate",
    "not_equal_to",
    "plus",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- Each operator as an object that can be given to an algorithm --------------------------------
    // `plus<int>` takes two ints; `plus<>`, what it is given (C++14).

    template <class T = void>
    struct plus {
        T operator()(const T& a, const T& b) const { return a + b; }
    };
    template <>
    struct plus<void> {
        template <class A, class B>
        auto operator()(const A& a, const B& b) const {
            return a + b;
        }
    };
    template <class T = void>
    struct minus {
        T operator()(const T& a, const T& b) const { return a - b; }
    };
    template <>
    struct minus<void> {
        template <class A, class B>
        auto operator()(const A& a, const B& b) const {
            return a - b;
        }
    };
    template <class T = void>
    struct multiplies {
        T operator()(const T& a, const T& b) const { return a * b; }
    };
    template <>
    struct multiplies<void> {
        template <class A, class B>
        auto operator()(const A& a, const B& b) const {
            return a * b;
        }
    };
    template <class T = void>
    struct divides {
        T operator()(const T& a, const T& b) const { return a / b; }
    };
    template <>
    struct divides<void> {
        template <class A, class B>
        auto operator()(const A& a, const B& b) const {
            return a / b;
        }
    };
    template <class T = void>
    struct modulus {
        T operator()(const T& a, const T& b) const { return a % b; }
    };
    template <>
    struct modulus<void> {
        template <class A, class B>
        auto operator()(const A& a, const B& b) const {
            return a % b;
        }
    };
    template <class T = void>
    struct negate {
        T operator()(const T& a) const { return -a; }
    };
    template <>
    struct negate<void> {
        template <class A>
        auto operator()(const A& a) const {
            return -a;
        }
    };
    template <class T = void>
    struct not_equal_to {
        bool operator()(const T& a, const T& b) const { return a != b; }
    };
    template <>
    struct not_equal_to<void> {
        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a != b;
        }
    };
    template <class T = void>
    struct less_equal {
        bool operator()(const T& a, const T& b) const { return a <= b; }
    };
    template <>
    struct less_equal<void> {
        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a <= b;
        }
    };
    template <class T = void>
    struct greater_equal {
        bool operator()(const T& a, const T& b) const { return a >= b; }
    };
    template <>
    struct greater_equal<void> {
        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a >= b;
        }
    };
    template <class T = void>
    struct logical_and {
        bool operator()(const T& a, const T& b) const { return a && b; }
    };
    template <>
    struct logical_and<void> {
        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a && b;
        }
    };
    template <class T = void>
    struct logical_or {
        bool operator()(const T& a, const T& b) const { return a || b; }
    };
    template <>
    struct logical_or<void> {
        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a || b;
        }
    };
    template <class T = void>
    struct logical_not {
        bool operator()(const T& a) const { return !a; }
    };
    template <>
    struct logical_not<void> {
        template <class A>
        bool operator()(const A& a) const {
            return !a;
        }
    };
    template <class T = void>
    struct bit_and {
        T operator()(const T& a, const T& b) const { return a & b; }
    };
    template <class T = void>
    struct bit_or {
        T operator()(const T& a, const T& b) const { return a | b; }
    };
    template <class T = void>
    struct bit_xor {
        T operator()(const T& a, const T& b) const { return a ^ b; }
    };
}
)cppi";

}  // namespace

LibraryPart LibraryParts::operators() noexcept {
    return {LibraryPart::Topic::Operators, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
