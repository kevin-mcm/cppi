#pragma once

/// @file MacroExpander.hpp
/// @brief Replaces macros with what they stand for.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/Macro.hpp"
#include "parse/PpToken.hpp"

#include <cppi/Diagnostic.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cppi::parse {

/// The macros defined at a point of the program, and the algorithm that
/// replaces them ([cpp.replace] in the standard): the arguments are replaced
/// first, except next to `#` and `##`; then the result is read again with what
/// follows it, where the macro's own name is an ordinary name.
class MacroExpander {
public:
    /// @param diagnostics Where mistakes are reported.
    explicit MacroExpander(std::vector<Diagnostic>& diagnostics) noexcept : diagnostics_(&diagnostics) {}

    /// The macro named `name`, or null.
    [[nodiscard]] Macro* find(std::string_view name);
    /// Defines `name`, or defines it again.
    void define(std::string_view name, Macro macro);
    /// Forgets `name`.
    void undefine(std::string_view name);

    /// Replaces the macro whose name is `tokens[at]`, which can take its
    /// arguments from the next lines too, up to a directive.
    /// @param tokens The tokens of the program.
    /// @param at Where the name is.
    /// @param out What is written in its place is added here.
    /// @return The token after its use, or `at` if it is not one: a macro with
    ///         parameters whose name has no `(` after it.
    std::size_t expand(std::span<const PpToken> tokens, std::size_t at, std::vector<PpToken>& out);

    /// Replaces every macro in `tokens`, as if nothing came after them.
    [[nodiscard]] std::vector<PpToken> expand_all(std::vector<PpToken> tokens);

    /// True once macros have gone past a limit: nothing more is read.
    [[nodiscard]] bool gave_up() const noexcept { return gave_up_; }

    /// Keeps a text for as long as the macros.
    [[nodiscard]] std::string_view keep(std::string text);

    /// Tokens that the macros of a program can write, all together.
    static constexpr std::uint32_t kMaxTokens = 65'536;
    /// Macros inside the arguments of others.
    static constexpr std::uint32_t kMaxNesting = 200;

private:
    /// Tokens that are being read.
    struct Context {
        /// The tokens: `owned`, or those of the program.
        std::span<const PpToken> tokens;
        /// The next one.
        std::size_t next = 0;
        /// What the use of a macro became.
        std::vector<PpToken> owned;
        /// That macro; null for the program and for an argument.
        Macro* macro = nullptr;
    };
    /// An argument of a macro.
    struct Argument {
        /// As it is written.
        std::vector<PpToken> written;
        /// With its macros replaced, once it is needed.
        std::optional<std::vector<PpToken>> expanded;
    };

    /// Reads tokens into `out`, replacing macros, until there are no more; or,
    /// if `one_use`, until the end of the first one.
    void replace(std::vector<PpToken>& out, bool one_use);
    /// Starts to read what the macro `name` stands for.
    void open(const PpToken& name, Macro& macro);
    /// Ends the last context.
    void close();
    /// Goes past what stands for nothing, and ends the contexts that have been read whole.
    void skip_nothing();
    /// The index of the next token of `context`. The uses of the program go
    /// on in the next lines, but not after a directive.
    [[nodiscard]] static std::size_t ahead(const Context& context) noexcept;
    /// Reads the next token of the last context (PpKind::End: there are no more).
    [[nodiscard]] PpToken take();
    /// True if the next token is a `(`.
    [[nodiscard]] bool call_follows();
    /// Reads the arguments of the macro `name`. False if they are wrong, once reported.
    /// @param use The place of the name; on return, that of the whole use.
    [[nodiscard]] bool collect(const PpToken& name, const Macro& macro, std::vector<Argument>& arguments,
                               SourceRange& use);
    /// The argument with its macros replaced.
    [[nodiscard]] const std::vector<PpToken>& expanded(Argument& argument);
    /// Tokens [from, to) of the body of `macro` with the arguments in place.
    [[nodiscard]] std::vector<PpToken> substitute(const Macro& macro, std::size_t from, std::size_t to,
                                                  std::vector<Argument>& arguments, SourceRange use);
    /// `#`: the spelling of `tokens` as a string literal.
    [[nodiscard]] PpToken spell(const std::vector<PpToken>& tokens, SourceRange use);
    /// `##`: joins `right` to `left`. False if they do not make one token, once reported.
    [[nodiscard]] bool paste(PpToken& left, const PpToken& right, SourceRange use);
    /// Counts tokens that macros write. False once there are too many.
    [[nodiscard]] bool count(std::size_t tokens);

    /// Where mistakes are reported.
    std::vector<Diagnostic>* diagnostics_;
    /// The macros, by name.
    std::map<std::string_view, Macro, std::less<>> macros_;
    /// Spellings that are not in the program.
    std::deque<std::string> texts_;
    /// What is being read, the last one first.
    std::vector<Context> contexts_;
    /// Contexts that stay open for now: what is read ends with the last of them.
    std::size_t floor_ = 0;
    /// Arguments being replaced inside others.
    std::uint32_t depth_ = 0;
    /// Tokens written by macros.
    std::size_t written_ = 0;
    /// There was white space around what stands for nothing: the next token has it.
    bool space_ = false;
    /// The name of the macro used in the program, or the condition being read.
    SourceRange use_;
    /// A limit was passed.
    bool gave_up_ = false;
};

}  // namespace cppi::parse
