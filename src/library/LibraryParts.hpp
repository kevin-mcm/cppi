#pragma once

/// @file LibraryParts.hpp
/// @brief The parts of the library that only go with the programs that need them.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryPart.hpp"

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

namespace cppi::library {

/// The standard library, apart from the prelude.
class LibraryParts {
public:
    /// All of them, in the order in which they are compiled: each one after those that it uses.
    [[nodiscard]] static std::span<const LibraryPart> all() noexcept;
    /// The indices in all() of those that `source`, a program, needs.
    [[nodiscard]] static std::vector<std::size_t> needed_by(std::string_view source);

private:
    // One function for each LibraryPart::Topic, in a file with its name.
    static LibraryPart algorithms() noexcept;
    static LibraryPart callables() noexcept;
    static LibraryPart pointers() noexcept;
    static LibraryPart values() noexcept;
    static LibraryPart sequences() noexcept;
    static LibraryPart associative() noexcept;
    static LibraryPart types() noexcept;
    static LibraryPart concurrency() noexcept;
};

}  // namespace cppi::library
