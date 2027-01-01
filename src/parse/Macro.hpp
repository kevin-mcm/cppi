#pragma once

/// @file Macro.hpp
/// @brief What `#define` gives a name to.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/PpToken.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace cppi::parse {

/// What `#define` gives a name to.
struct Macro {
    /// Who defined it.
    enum class Origin : std::uint8_t {
        Program,  ///< the program
        Header,   ///< a standard header: the program can define it again
        Cppi,     ///< cppi, for every program (`__cplusplus`): it cannot change
    };
    /// Who defined it.
    Origin origin = Origin::Program;
    /// It takes arguments: `#define MAX(a, b)`.
    bool function = false;
    /// It takes any number of arguments: the last parameter is `__VA_ARGS__`.
    bool variadic = false;
    /// `__LINE__`: the line where it is used.
    bool line = false;
    /// The names of its parameters.
    std::vector<std::string_view> parameters;
    /// What is written in its place.
    std::vector<PpToken> body;
    /// For each token of the body, the parameter that it names.
    std::vector<std::optional<std::size_t>> parameter_of;
    /// Uses that are being replaced now: its own name inside them stays as it is.
    std::uint32_t open = 0;

    /// True if `other` is the same definition: repeating it is allowed.
    [[nodiscard]] bool same_as(const Macro& other) const;
};

}  // namespace cppi::parse
