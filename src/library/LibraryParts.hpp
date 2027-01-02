#pragma once

/// @file LibraryParts.hpp
/// @brief The parts of the library that only go with the programs that need them.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "cppi/Standard.hpp"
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
    /// The indices in all() of those that `source`, a program of `standard`, needs.
    [[nodiscard]] static std::vector<std::size_t> needed_by(std::string_view source, Standard standard);
    /// True if `name` is a function of C: its header also declares it outside std, as in `sqrt(2.0)`.
    [[nodiscard]] static bool is_of_c(std::string_view name) noexcept;

private:
    // One function for each LibraryPart::Topic, in a file with its name.
    static LibraryPart iterators() noexcept;
    static LibraryPart operators() noexcept;
    static LibraryPart algorithms() noexcept;
    static LibraryPart callables() noexcept;
    static LibraryPart pointers() noexcept;
    static LibraryPart values() noexcept;
    static LibraryPart functions() noexcept;
    static LibraryPart numbers() noexcept;
    static LibraryPart texts() noexcept;
    static LibraryPart streams() noexcept;
    static LibraryPart formats() noexcept;
    static LibraryPart sequences() noexcept;
    static LibraryPart containers() noexcept;
    static LibraryPart lists() noexcept;
    static LibraryPart deques() noexcept;
    static LibraryPart associative() noexcept;
    static LibraryPart unordered() noexcept;
    static LibraryPart types() noexcept;
    static LibraryPart anything() noexcept;
    static LibraryPart spans() noexcept;
    static LibraryPart concurrency() noexcept;
};

}  // namespace cppi::library
