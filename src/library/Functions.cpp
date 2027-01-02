/// @file Functions.cpp
/// @brief The part of the library about the functions of C: std::sqrt, std::toupper, std::strlen....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "abs",       "acos",     "acosh",     "asin",    "asinh",   "atan",    "atan2",  "atanh",   "atoi",    "cbrt",
    "ceil",      "copysign", "cos",       "cosh",    "erf",     "erfc",    "exp",    "exp2",    "expm1",   "fabs",
    "fdim",      "floor",    "fma",       "fmax",    "fmin",    "fmod",    "hypot",  "isalnum", "isalpha", "isblank",
    "iscntrl",   "isdigit",  "isfinite",  "isgraph", "isinf",   "islower", "isnan",  "isprint", "ispunct", "isspace",
    "isupper",   "isxdigit", "ldexp",     "llround", "log",     "log10",   "log1p",  "log2",    "lround",  "modf",
    "nearbyint", "pow",      "remainder", "rint",    "round",   "signbit", "sin",    "sinh",    "sqrt",    "strcat",
    "strchr",    "strcmp",   "strcpy",    "strlen",  "strncmp", "strncpy", "strstr", "tan",     "tanh",    "tgamma",
    "tolower",   "toupper",  "trunc",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- Numbers: std::sqrt, std::pow, std::abs... ----------------------------------------------
    // What the machine calculates: each function has its place in MathFunctions.

    enum {
        __m_sqrt, __m_cbrt, __m_exp, __m_exp2, __m_expm1, __m_log, __m_log2, __m_log10, __m_log1p, __m_sin, __m_cos,
        __m_tan, __m_asin, __m_acos, __m_atan, __m_atan2, __m_sinh, __m_cosh, __m_tanh, __m_asinh, __m_acosh, __m_atanh,
        __m_pow, __m_hypot, __m_fmod, __m_remainder, __m_floor, __m_ceil, __m_trunc, __m_round, __m_rint, __m_erf,
        __m_erfc, __m_tgamma
    };
    double sqrt(double x) { return __cppi_math(__m_sqrt, x, 0); }
    double cbrt(double x) { return __cppi_math(__m_cbrt, x, 0); }
    double exp(double x) { return __cppi_math(__m_exp, x, 0); }
    double exp2(double x) { return __cppi_math(__m_exp2, x, 0); }
    double expm1(double x) { return __cppi_math(__m_expm1, x, 0); }
    double log(double x) { return __cppi_math(__m_log, x, 0); }
    double log2(double x) { return __cppi_math(__m_log2, x, 0); }
    double log10(double x) { return __cppi_math(__m_log10, x, 0); }
    double log1p(double x) { return __cppi_math(__m_log1p, x, 0); }
    double sin(double x) { return __cppi_math(__m_sin, x, 0); }
    double cos(double x) { return __cppi_math(__m_cos, x, 0); }
    double tan(double x) { return __cppi_math(__m_tan, x, 0); }
    double asin(double x) { return __cppi_math(__m_asin, x, 0); }
    double acos(double x) { return __cppi_math(__m_acos, x, 0); }
    double atan(double x) { return __cppi_math(__m_atan, x, 0); }
    double atan2(double y, double x) { return __cppi_math(__m_atan2, y, x); }
    double sinh(double x) { return __cppi_math(__m_sinh, x, 0); }
    double cosh(double x) { return __cppi_math(__m_cosh, x, 0); }
    double tanh(double x) { return __cppi_math(__m_tanh, x, 0); }
    double asinh(double x) { return __cppi_math(__m_asinh, x, 0); }
    double acosh(double x) { return __cppi_math(__m_acosh, x, 0); }
    double atanh(double x) { return __cppi_math(__m_atanh, x, 0); }
    double pow(double x, double y) { return __cppi_math(__m_pow, x, y); }
    double hypot(double x, double y) { return __cppi_math(__m_hypot, x, y); }
    double hypot(double x, double y, double z) { return hypot(hypot(x, y), z); }
    double fmod(double x, double y) { return __cppi_math(__m_fmod, x, y); }
    double remainder(double x, double y) { return __cppi_math(__m_remainder, x, y); }
    double floor(double x) { return __cppi_math(__m_floor, x, 0); }
    double ceil(double x) { return __cppi_math(__m_ceil, x, 0); }
    double trunc(double x) { return __cppi_math(__m_trunc, x, 0); }
    double round(double x) { return __cppi_math(__m_round, x, 0); }
    double rint(double x) { return __cppi_math(__m_rint, x, 0); }
    double nearbyint(double x) { return __cppi_math(__m_rint, x, 0); }
    long lround(double x) { return static_cast<long>(round(x)); }
    long llround(double x) { return static_cast<long>(round(x)); }
    double erf(double x) { return __cppi_math(__m_erf, x, 0); }
    double erfc(double x) { return __cppi_math(__m_erfc, x, 0); }
    double tgamma(double x) { return __cppi_math(__m_tgamma, x, 0); }

    constexpr int abs(int x) { return x < 0 ? -x : x; }
    constexpr long abs(long x) { return x < 0 ? -x : x; }
    constexpr double abs(double x) { return x <= 0 ? 0.0 - x : x; }
    constexpr double fabs(double x) { return abs(x); }
    constexpr bool isnan(double x) { return x != x; }
    constexpr bool isinf(double x) { return x > 1.7976931348623157e308 || x < -1.7976931348623157e308; }
    constexpr bool isfinite(double x) { return x - x == 0; }
    bool signbit(double x) { return x < 0 || (x == 0 && 1 / x < 0); }
    double copysign(double x, double sign) { return signbit(x) == signbit(sign) ? x : -x; }
    constexpr double fmin(double a, double b) { return a < b || b != b ? a : b; }
    constexpr double fmax(double a, double b) { return a > b || b != b ? a : b; }
    constexpr double fdim(double a, double b) { return a > b ? a - b : 0; }
    constexpr double fma(double a, double b, double c) { return a * b + c; }
    double modf(double x, double* whole) {
        *whole = trunc(x);
        return isinf(x) ? 0 : x - *whole;
    }
    double ldexp(double x, int power) { return x * exp2(power); }

    // --- Letters: std::isdigit, std::toupper... -------------------------------------------------

    int isupper(int c) { return c >= 'A' && c <= 'Z' ? 1 : 0; }
    int islower(int c) { return c >= 'a' && c <= 'z' ? 1 : 0; }
    int isdigit(int c) { return c >= '0' && c <= '9' ? 1 : 0; }
    int isalpha(int c) { return isupper(c) | islower(c); }
    int isalnum(int c) { return isalpha(c) | isdigit(c); }
    int isxdigit(int c) { return isdigit(c) != 0 || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') ? 1 : 0; }
    int isspace(int c) { return c == ' ' || (c >= '\t' && c <= '\r') ? 1 : 0; }
    int isblank(int c) { return c == ' ' || c == '\t' ? 1 : 0; }
    int iscntrl(int c) { return (c >= 0 && c < ' ') || c == 127 ? 1 : 0; }
    int isprint(int c) { return c >= ' ' && c < 127 ? 1 : 0; }
    int isgraph(int c) { return c > ' ' && c < 127 ? 1 : 0; }
    int ispunct(int c) { return isgraph(c) != 0 && isalnum(c) == 0 ? 1 : 0; }
    int toupper(int c) { return islower(c) != 0 ? c - 'a' + 'A' : c; }
    int tolower(int c) { return isupper(c) != 0 ? c - 'A' + 'a' : c; }

    // --- Texts of C: letters up to a '\0' -------------------------------------------------------

    size_t strlen(const char* text) { return __length(text); }
    int strncmp(const char* a, const char* b, size_t most) {
        for (size_t i = 0; i < most; ++i) {
            if (a[i] != b[i]) {
                return static_cast<unsigned char>(a[i]) < static_cast<unsigned char>(b[i]) ? -1 : 1;
            }
            if (a[i] == '\0') {
                break;
            }
        }
        return 0;
    }
    int strcmp(const char* a, const char* b) { return strncmp(a, b, __length(a) + 1); }
    char* strcpy(char* to, const char* from) {
        __cppi_copy_chars(to, from, __length(from) + 1);
        return to;
    }
    char* strncpy(char* to, const char* from, size_t count) {
        bool ended = false;
        for (size_t i = 0; i < count; ++i) {
            to[i] = ended ? '\0' : from[i];
            ended = ended || from[i] == '\0';
        }
        return to;
    }
    char* strcat(char* to, const char* from) {
        strcpy(to + __length(to), from);
        return to;
    }
    const char* strchr(const char* text, int c) {
        for (;; ++text) {
            if (*text == static_cast<char>(c)) {
                return text;
            }
            if (*text == '\0') {
                return 0;
            }
        }
    }
    const char* strstr(const char* text, const char* other) {
        const int length = __length(other);
        for (; strncmp(text, other, length) != 0; ++text) {
            if (*text == '\0') {
                return 0;
            }
        }
        return text;
    }
    int atoi(const char* text) {
        while (isspace(*text) != 0) {
            ++text;
        }
        const bool negative = *text == '-';
        text += *text == '-' || *text == '+' ? 1 : 0;
        int value = 0;
        for (; isdigit(*text) != 0; ++text) {
            value = value * 10 - (*text - '0');
        }
        return negative ? value : -value;
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::functions() noexcept {
    return {LibraryPart::Topic::Functions, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
