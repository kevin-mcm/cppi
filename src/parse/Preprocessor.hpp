#pragma once

/// @file Preprocessor.hpp
/// @brief What happens to a program before it is parsed: directives and macros.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/SourceMap.hpp"

#include <cppi/Diagnostic.hpp>
#include <cppi/Options.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace cppi::parse {

/// What Preprocessor::process() returns.
struct PreprocessResult {
    /// The program with its macros replaced and without its directives (but
    /// for `#include`) and the code that they leave out. Each of its lines is
    /// the same line of the program.
    std::string text;
    /// Where the code that macros wrote comes from.
    SourceMap map;
    /// Errors, and the warnings of `#warning`.
    std::vector<Diagnostic> diagnostics;

    /// True if there are no errors: the text can be parsed.
    [[nodiscard]] bool ok() const noexcept;
};

/// The preprocessor of C++: `#define`, `#if` and the rest. It works on the
/// text of the program, as in a compiler, so a macro can be any part of the
/// code. See docs/adr/0012-preprocessor.md.
class Preprocessor {
public:
    /// @param options The standard of the program and what the player has not unlocked.
    explicit Preprocessor(const Options& options) noexcept : options_(&options) {}

    /// Carries out the directives of a program and replaces its macros.
    /// @param source The program.
    [[nodiscard]] PreprocessResult process(std::string_view source) const;

    /// Mistakes reported in one program.
    static constexpr std::size_t kMaxErrors = 10;

private:
    /// The standard and what is locked.
    const Options* options_;
};

}  // namespace cppi::parse
