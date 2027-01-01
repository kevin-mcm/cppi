#pragma once

/// @file Headers.hpp
/// @brief The standard headers that cppi has something from, and their macros.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <cppi/Standard.hpp>

#include <string_view>

namespace cppi::library {

/// The standard headers. The library is there without them (see Prelude), so
/// including one only defines its macros.
class Headers {
public:
    /// True if cppi has something from `<name>` in `standard`.
    [[nodiscard]] static bool has(std::string_view name, Standard standard) noexcept;

    /// The macros that `<name>` defines, as they are written after `#define`,
    /// one in each line ("" if it has none).
    /// @param name The header, without its brackets.
    /// @param ndebug True if the program has defined `NDEBUG`, which turns `assert` off.
    [[nodiscard]] static std::string_view macros(std::string_view name, bool ndebug) noexcept;
};

}  // namespace cppi::library
