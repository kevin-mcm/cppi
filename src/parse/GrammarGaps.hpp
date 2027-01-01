#pragma once

/// @file GrammarGaps.hpp
/// @brief What C++ has and the grammar of tree-sitter does not.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <optional>
#include <string>
#include <string_view>

namespace cppi::parse {

/// Writes correct C++ that the grammar cannot read in a way that it can. Nothing changes place:
/// a mistake is still reported where the player wrote it.
class GrammarGaps {
public:
    /// `source` in the way that the grammar reads, or nullopt if it reads it as it is.
    [[nodiscard]] static std::optional<std::string> fill(std::string_view source);
};

}  // namespace cppi::parse
