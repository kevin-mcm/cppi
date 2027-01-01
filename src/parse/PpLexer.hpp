#pragma once

/// @file PpLexer.hpp
/// @brief Splits a program into preprocessing tokens.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/PpToken.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cppi::parse {

/// Splits a program into preprocessing tokens. Nothing is a mistake for it: a
/// strange character, or a quote that never closes with the rest of its line,
/// is a token too, because the code that `#if` leaves out can have them.
class PpLexer {
public:
    /// @param source The program; it must outlive the tokens, and so must the lexer.
    explicit PpLexer(std::string_view source);

    /// Every token, with one for the end of each line and one for the end of the program.
    [[nodiscard]] std::vector<PpToken> run();

    /// A token read at the start of a text.
    struct Read {
        /// Its kind.
        PpKind kind = PpKind::Other;
        /// Its length.
        std::size_t length = 0;
    };
    /// The first token of `text`, which begins with neither white space nor a comment.
    [[nodiscard]] static Read read(std::string_view text) noexcept;

    /// True if `left` and `right` have to be kept apart: written together, they
    /// would be read as other tokens (`-` and `-`, or `int` and `hay`).
    [[nodiscard]] static bool meet(const PpToken& left, const PpToken& right);

private:
    /// A `\` at the end of a line, which joins it with the next.
    struct Joint {
        std::size_t at = 0;      ///< where it was, in the joined text
        std::size_t length = 0;  ///< bytes taken out
    };
    /// Takes the joints out of the program.
    void join_lines();
    /// The byte of the program that byte `at` of the joined text comes from.
    [[nodiscard]] std::uint32_t in_source(std::size_t at) noexcept;
    /// The line and the column of a byte of the program. Bytes must be asked for in order.
    [[nodiscard]] SourceLocation locate(std::uint32_t byte) noexcept;

    /// The program.
    std::string_view source_;
    /// The program with its lines joined; empty if none has to be.
    std::string joined_;
    /// Where the joints were, in order.
    std::vector<Joint> joints_;
    /// Joints already passed, and the bytes they took out.
    std::size_t next_joint_ = 0;
    /// Bytes that the joints already passed took out.
    std::size_t removed_ = 0;
    /// The line of the last byte located, and where that line starts.
    std::uint32_t line_ = 1;
    /// The first byte of that line.
    std::uint32_t line_start_ = 0;
    /// The last byte located.
    std::uint32_t located_ = 0;
};

}  // namespace cppi::parse
