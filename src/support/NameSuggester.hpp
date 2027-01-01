#pragma once

/// @file NameSuggester.hpp
/// @brief "Did you mean ...?": finds the candidate closest to a misspelled
/// name.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cppi::detail {

/// Suggests a correction for a misspelled name.
class NameSuggester {
public:
    /// Closest candidate within a small edit distance, or nullopt.
    [[nodiscard]] static std::optional<std::string> closest(std::string_view name,
                                                            const std::vector<std::string>& candidates);

private:
    /// Levenshtein distance between `a` and `b`.
    [[nodiscard]] static std::size_t edit_distance(std::string_view a, std::string_view b);
};

}  // namespace cppi::detail
