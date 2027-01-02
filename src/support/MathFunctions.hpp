#pragma once

/// @file MathFunctions.hpp
/// @brief The mathematical functions that the library asks the virtual machine for.
///
/// @author kevin-mcm
/// @date 2027-01-02

#include <cstdint>

namespace cppi::detail {

/// The functions of `<cmath>` that are calculated by the machine and not by code of the library.
class MathFunctions {
public:
    /// Function number `which` of the list in library/Functions.cpp. `y` is the second number, if it takes two.
    [[nodiscard]] static double call(std::int64_t which, double x, double y);
};

}  // namespace cppi::detail
