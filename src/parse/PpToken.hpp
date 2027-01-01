#pragma once

/// @file PpToken.hpp
/// @brief The pieces that the preprocessor works with.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <cppi/SourceRange.hpp>

#include <cstdint>
#include <string_view>

namespace cppi::parse {

/// Kinds of preprocessing tokens.
enum class PpKind : std::uint8_t {
    Identifier,  ///< a name or a keyword
    Number,      ///< a numeric literal
    Character,   ///< a character literal, with its prefix
    String,      ///< a string literal, with its prefix
    Punctuator,  ///< an operator or a separator, the longest that can be read
    Other,       ///< what belongs to no other kind: a strange character, a quote that never closes
    Newline,     ///< the end of a line
    Nothing,     ///< what an empty argument leaves next to `##`
    End,         ///< the end of the program
};

/// A preprocessing token: one of the program, or a copy of it that a macro wrote.
struct PpToken {
    /// Its kind.
    PpKind kind = PpKind::End;
    /// White space or a comment comes before it.
    bool space = false;
    /// The name of a macro that was read inside itself: it is never replaced.
    bool painted = false;
    /// The body of a macro wrote it: the program does not have it there.
    bool written = false;
    /// Its first byte in the program.
    std::uint32_t begin = 0;
    /// The byte after its last one.
    std::uint32_t end = 0;
    /// Its spelling, without the `\` that join lines.
    std::string_view text;
    /// Where a mistake in it is reported: its own place, or that of the macro that wrote it.
    SourceRange place;

    /// True for the operator or separator `punctuator`.
    [[nodiscard]] bool is(std::string_view punctuator) const noexcept {
        return kind == PpKind::Punctuator && text == punctuator;
    }
    /// True for the name `name`.
    [[nodiscard]] bool named(std::string_view name) const noexcept {
        return kind == PpKind::Identifier && text == name;
    }
};

}  // namespace cppi::parse
