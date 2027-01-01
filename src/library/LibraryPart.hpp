#pragma once

/// @file LibraryPart.hpp
/// @brief A part of the standard library that only some programs need.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <cstdint>
#include <string_view>

namespace cppi::library {

/// Code of the library that is compiled after the prelude, and only for the
/// programs that use it, which pay for it in time.
struct LibraryPart {
    /// What it is about.
    enum class Topic : std::uint8_t {
        Types,        ///< std::is_same, std::conditional, std::decay...
        Concurrency,  ///< threads, locks, atomics and time
    };
    Topic topic;
    /// Its C++ code.
    std::string_view source;
    /// True if `word`, of a program, can name something of this part.
    bool (*names)(std::string_view word) noexcept;
};

}  // namespace cppi::library
