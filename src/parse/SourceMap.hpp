#pragma once

/// @file SourceMap.hpp
/// @brief Where the code that macros wrote comes from.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include <cppi/Diagnostic.hpp>
#include <cppi/SourceRange.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace cppi::parse {

/// Relates the text that the parser reads, with its macros replaced, to the
/// program as the player wrote it. Every line of the text is the same line of
/// the program: in those that macros change, the map says what each part is.
class SourceMap {
public:
    /// From `at` on, `length` bytes of the text are those of the program from
    /// column `column` of the same line.
    void add_copy(SourceLocation at, std::uint32_t length, std::uint32_t column);
    /// A piece that the use of a macro left in the text.
    struct Piece {
        /// Where it is in the text.
        SourceLocation at;
        /// Its length.
        std::uint32_t length = 0;
        /// Its first byte in the text.
        std::uint32_t offset = 0;
        /// Where a mistake in it is reported.
        SourceRange place;
        /// The use of the macro, with its arguments.
        SourceRange use;
        /// The body of a macro wrote it; otherwise, it was an argument.
        bool written = false;
    };
    /// Adds a piece. Pieces and copies are added in the order of the text.
    void add_piece(const Piece& piece);

    /// True if no macro changed the text.
    [[nodiscard]] bool empty() const noexcept { return parts_.empty(); }

    /// The place in the program of a range of the text. What the program has
    /// as it is keeps its exact place; what the body of a macro wrote has that
    /// of its use.
    [[nodiscard]] SourceRange original(SourceRange range) const noexcept;

    /// Adds a note after every error and warning about code that a macro
    /// wrote, with what the macro became: the player does not see that code.
    /// @param diagnostics Diagnostics about the program.
    /// @param source The program.
    /// @param text The text, which this map describes.
    void explain(std::vector<Diagnostic>& diagnostics, std::string_view source, std::string_view text) const;

private:
    /// A part of a line of the text.
    struct Part {
        std::uint32_t line = 0;    ///< its line
        std::uint32_t begin = 0;   ///< its first column in the text
        std::uint32_t end = 0;     ///< the column after its last one
        std::uint32_t offset = 0;  ///< its first byte in the text
        std::uint32_t outer = 0;   ///< pieces before it that the body of the macro used in the program wrote
        bool copied = false;       ///< the program has it as it is, from `place.begin` on
        bool written = false;      ///< the body of a macro wrote it
        SourceRange place;         ///< where a mistake in it is reported
        SourceRange use;           ///< the use of the macro it comes from, or all of it if copied
    };
    /// True if the body of the macro used in the program wrote `part`, and not that of one in its arguments.
    [[nodiscard]] static bool is_outer(const Part& part) noexcept;
    /// The last part that starts before `at` (at it too, if `or_at`), if it is in the same line.
    [[nodiscard]] const Part* part_before(SourceLocation at, bool or_at) const noexcept;
    /// What a macro wrote that a diagnostic about `range` is about, or null.
    [[nodiscard]] const Part* behind(SourceRange range) const noexcept;
    /// All that the macro that wrote `part` became.
    [[nodiscard]] std::string_view written_around(const Part& part, std::string_view text) const noexcept;

    /// The parts, in the order of the text.
    std::vector<Part> parts_;
};

}  // namespace cppi::parse
