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
        Iterators,    ///< std::next, std::begin, std::back_inserter...
        Operators,    ///< std::plus, std::logical_not...
        Algorithms,   ///< std::sort, std::find, std::accumulate...
        Callables,    ///< std::function, std::invoke, std::ref
        Pointers,     ///< std::unique_ptr, std::shared_ptr...
        Values,       ///< std::tuple, std::optional, std::variant...
        Functions,    ///< the functions of C: std::sqrt, std::toupper, std::strlen...
        Numbers,      ///< std::numeric_limits, std::numbers
        Texts,        ///< std::string_view, std::stoi...
        Streams,      ///< std::setw, std::fixed, std::stringstream...
        Formats,      ///< std::format, std::print...
        Sequences,    ///< std::array
        Containers,   ///< what the containers made of nodes share
        Lists,        ///< std::list
        Deques,       ///< std::deque, std::queue, std::stack...
        Associative,  ///< std::set, std::map...
        Unordered,    ///< std::hash, std::unordered_set, std::unordered_map...
        Types,        ///< std::is_same, std::conditional, std::decay...
        Anything,     ///< std::any
        Spans,        ///< std::span
        Concurrency,  ///< threads, locks, atomics and time
    };
    Topic topic;
    /// Its C++ code.
    std::string_view source;
    /// What it declares, in alphabetical order: a program that has one of these names needs it.
    /// `<<hex` only counts after `::`, `<<` or `>>`, or if the program brings the names of std and
    /// its standard has this one: it is a word that programs use for other things. `.width(` is a
    /// member of an object, called with something.
    std::span<const std::string_view> names;
    /// True if `word`, which is not one of them, names something of this part too, as
    /// `atomic_int` does. Null if there are no such words.
    bool (*also)(std::string_view word) noexcept;
    /// The parts whose names its code uses.
    std::span<const Topic> uses;
};

}  // namespace cppi::library
