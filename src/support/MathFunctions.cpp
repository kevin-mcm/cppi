/// @file MathFunctions.cpp
/// @brief Implementation of MathFunctions.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-02

#include "support/MathFunctions.hpp"

#include <array>
#include <cmath>
#include <cstddef>

namespace cppi::detail {

namespace {

using Function = double (*)(double, double);

constexpr std::array<Function, 34> kFunctions{
    [](double x, double) { return std::sqrt(x); },      [](double x, double) { return std::cbrt(x); },
    [](double x, double) { return std::exp(x); },       [](double x, double) { return std::exp2(x); },
    [](double x, double) { return std::expm1(x); },     [](double x, double) { return std::log(x); },
    [](double x, double) { return std::log2(x); },      [](double x, double) { return std::log10(x); },
    [](double x, double) { return std::log1p(x); },     [](double x, double) { return std::sin(x); },
    [](double x, double) { return std::cos(x); },       [](double x, double) { return std::tan(x); },
    [](double x, double) { return std::asin(x); },      [](double x, double) { return std::acos(x); },
    [](double x, double) { return std::atan(x); },      [](double y, double x) { return std::atan2(y, x); },
    [](double x, double) { return std::sinh(x); },      [](double x, double) { return std::cosh(x); },
    [](double x, double) { return std::tanh(x); },      [](double x, double) { return std::asinh(x); },
    [](double x, double) { return std::acosh(x); },     [](double x, double) { return std::atanh(x); },
    [](double x, double y) { return std::pow(x, y); },  [](double x, double y) { return std::hypot(x, y); },
    [](double x, double y) { return std::fmod(x, y); }, [](double x, double y) { return std::remainder(x, y); },
    [](double x, double) { return std::floor(x); },     [](double x, double) { return std::ceil(x); },
    [](double x, double) { return std::trunc(x); },     [](double x, double) { return std::round(x); },
    [](double x, double) { return std::nearbyint(x); }, [](double x, double) { return std::erf(x); },
    [](double x, double) { return std::erfc(x); },      [](double x, double) { return std::tgamma(x); },
};

}  // namespace

double MathFunctions::call(std::int64_t which, double x, double y) {
    const auto index = static_cast<std::size_t>(which);
    return index < kFunctions.size() ? kFunctions[index](x, y) : 0;
}

}  // namespace cppi::detail
