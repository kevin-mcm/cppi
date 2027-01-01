#pragma once

/// @file LibraryParts.hpp
/// @brief Finds the parts of the standard library that a program needs.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryPart.hpp"

#include <span>
#include <string_view>
#include <vector>

namespace cppi::library {

/// Every part of the library but the prelude, which goes with all the programs.
class LibraryParts {
public:
    /// All of them, in the order in which they are compiled: each one after those that it uses.
    [[nodiscard]] static std::span<const LibraryPart> all() noexcept;
    /// The indices in all() of those that `source`, a program, needs.
    [[nodiscard]] static std::vector<std::size_t> needed_by(std::string_view source);

    /// The part about types: see LibraryPart::Topic::Types.
    [[nodiscard]] static LibraryPart types() noexcept;
    /// The part about threads: see LibraryPart::Topic::Concurrency.
    [[nodiscard]] static LibraryPart concurrency() noexcept;
};

}  // namespace cppi::library
