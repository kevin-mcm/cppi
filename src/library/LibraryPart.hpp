#pragma once

/// @file LibraryPart.hpp
/// @brief A part of the library that only goes with the programs that need it.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <cstdint>
#include <span>
#include <string_view>

namespace cppi::library {

/// Code of the library that is compiled after the prelude, and only for the
/// programs that use it, which pay for it in time.
struct LibraryPart {
    /// What it is about.
    enum class Topic : std::uint8_t {
        Algorithms,   ///< std::sort, std::find, std::accumulate...
        Callables,    ///< std::function, std::invoke, std::ref
        Pointers,     ///< std::unique_ptr, std::shared_ptr...
        Values,       ///< std::tuple, std::optional, std::variant...
        Sequences,    ///< std::array, std::queue, std::stack...
        Associative,  ///< std::map...
        Types,        ///< std::is_same, std::conditional, std::decay...
        Concurrency,  ///< threads, locks, atomics and time
    };
    Topic topic;
    /// Its C++ code.
    std::string_view source;
    /// What it declares, in alphabetical order: a program that has one of these names needs it.
    std::span<const std::string_view> names;
    /// True if `word`, which is not one of them, names something of this part too, as
    /// `atomic_int` does. Null if there are no such words.
    bool (*also)(std::string_view word) noexcept;
    /// The parts whose names its code uses.
    std::span<const Topic> uses;
};

}  // namespace cppi::library
