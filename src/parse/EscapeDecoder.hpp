#pragma once

/// @file EscapeDecoder.hpp
/// @brief Escape sequences of string and character literals.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <optional>
#include <string>
#include <string_view>

namespace cppi::parse {

/// Decodes the escape sequences of string and character literals.
class EscapeDecoder {
public:
    /// What `body`, the text between the quotes, stands for (`\n` is the end
    /// of a line), or nullopt if an escape sequence is not valid.
    [[nodiscard]] static std::optional<std::string> decode(std::string_view body);
};

}  // namespace cppi::parse
