/// @file Numbers.cpp
/// @brief The part of the library about what fits in each type of number, and the constants of mathematics:
/// std::numeric_limits, std::numbers.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "numbers",
    "numeric_limits",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::numeric_limits ---------------------------------------------------------------------
    // What fits in each type of number.

    template <class T>
    struct numeric_limits {
        static constexpr bool is_specialized = false;
    };
    template <class T>
        requires(__cppi_is_integral<T>())
    struct numeric_limits<T> {
        static constexpr bool is_specialized = true;
        static constexpr bool is_integer = true;
        static constexpr bool is_exact = true;
        static constexpr bool is_signed = __cppi_is_signed<T>();
        static constexpr bool has_infinity = false;
        static constexpr int digits = __cppi_is_same<T, bool>() ? 1 : static_cast<int>(sizeof(T)) * 8 - is_signed;
        static constexpr int digits10 = digits * 643 / 2136;
        static constexpr int radix = 2;

        static constexpr T max() { return static_cast<T>(18446744073709551615UL >> (64 - digits)); }
        static constexpr T min() { return static_cast<T>(is_signed ? -static_cast<long>(max()) - 1 : 0); }
        static constexpr T lowest() { return min(); }
        static constexpr T epsilon() { return 0; }
    };
    template <class T>
        requires(__cppi_is_floating_point<T>())
    struct numeric_limits<T> {
        static constexpr bool is_specialized = true;
        static constexpr bool is_integer = false;
        static constexpr bool is_exact = false;
        static constexpr bool is_signed = true;
        static constexpr bool has_infinity = true;
        static constexpr bool has_quiet_NaN = true;
        static constexpr int digits = 53;
        static constexpr int digits10 = 15;
        static constexpr int max_digits10 = 17;
        static constexpr int radix = 2;

        static constexpr T max() { return 1.7976931348623157e308; }
        static constexpr T min() { return 2.2250738585072014e-308; }
        static constexpr T lowest() { return -1.7976931348623157e308; }
        static constexpr T epsilon() { return 2.220446049250313e-16; }
        static constexpr T infinity() { return 1.7976931348623157e308 * 10; }
        static constexpr T quiet_NaN() { return infinity() * 0; }
    };

    // --- std::numbers (C++20) -------------------------------------------------------------------

    namespace numbers {
    template <class T>
    constexpr T e_v = 2.718281828459045;
    template <class T>
    constexpr T log2e_v = 1.4426950408889634;
    template <class T>
    constexpr T log10e_v = 0.4342944819032518;
    template <class T>
    constexpr T pi_v = 3.141592653589793;
    template <class T>
    constexpr T inv_pi_v = 0.3183098861837907;
    template <class T>
    constexpr T inv_sqrtpi_v = 0.5641895835477563;
    template <class T>
    constexpr T ln2_v = 0.6931471805599453;
    template <class T>
    constexpr T ln10_v = 2.302585092994046;
    template <class T>
    constexpr T sqrt2_v = 1.4142135623730951;
    template <class T>
    constexpr T sqrt3_v = 1.7320508075688772;
    template <class T>
    constexpr T inv_sqrt3_v = 0.5773502691896257;
    template <class T>
    constexpr T egamma_v = 0.5772156649015329;
    template <class T>
    constexpr T phi_v = 1.618033988749895;
    constexpr double e = 2.718281828459045;
    constexpr double log2e = 1.4426950408889634;
    constexpr double log10e = 0.4342944819032518;
    constexpr double pi = 3.141592653589793;
    constexpr double inv_pi = 0.3183098861837907;
    constexpr double inv_sqrtpi = 0.5641895835477563;
    constexpr double ln2 = 0.6931471805599453;
    constexpr double ln10 = 2.302585092994046;
    constexpr double sqrt2 = 1.4142135623730951;
    constexpr double sqrt3 = 1.7320508075688772;
    constexpr double inv_sqrt3 = 0.5773502691896257;
    constexpr double egamma = 0.5772156649015329;
    constexpr double phi = 1.618033988749895;
    }  // namespace numbers
}
)cppi";

}  // namespace

LibraryPart LibraryParts::numbers() noexcept {
    return {LibraryPart::Topic::Numbers, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
