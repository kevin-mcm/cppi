/// @file Preprocessor.cpp
/// @brief Implementation of Preprocessor.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/Preprocessor.hpp"

#include "library/Headers.hpp"
#include "parse/ConditionEvaluator.hpp"
#include "parse/MacroExpander.hpp"
#include "parse/PpLexer.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/NameSuggester.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

namespace cppi::parse {

using detail::DiagnosticFactory;
using detail::NameSuggester;

namespace {

constexpr std::array<std::string_view, 15> kDirectives{"define", "undef", "include", "if",   "ifdef",
                                                       "ifndef", "elif",  "elifdef", "else", "elifndef",
                                                       "endif",  "error", "warning", "line", "pragma"};

/// Names that macros cannot have: they mean something in directives, or they are operators.
constexpr std::array<std::string_view, 16> kReserved{"defined",     "__has_include", "__has_cpp_attribute",
                                                     "__VA_ARGS__", "__VA_OPT__",    "and",
                                                     "and_eq",      "bitand",        "bitor",
                                                     "compl",       "not",           "not_eq",
                                                     "or",          "or_eq",         "xor",
                                                     "xor_eq"};

/// The value of `__cplusplus`.
std::string_view version_of(Standard standard) noexcept {
    switch (standard) {
        case Standard::Cpp98: return "199711L";
        case Standard::Cpp11: return "201103L";
        case Standard::Cpp14: return "201402L";
        case Standard::Cpp17: return "201703L";
        case Standard::Cpp20: return "202002L";
        case Standard::Cpp23: return "202302L";
        case Standard::Cpp26: return "202400L";  // that of GCC and Clang, until the standard is published
    }
    return "199711L";
}

bool is_predefined(std::string_view name) noexcept {
    return name == "__cplusplus" || name == "__LINE__" || name == "__FILE__";
}

/// The work on one program.
class Run {
public:
    Run(std::string_view source, const Options& options)
        : source_(source), options_(options), lexer_(source), macros_(result_.diagnostics) {}

    PreprocessResult run();

private:
    /// An `#if` that has not met its `#endif`.
    struct Group {
        SourceRange range;           ///< the place of the directive
        std::string_view directive;  ///< its name
        bool outer = false;          ///< the code around it is compiled
        bool active = false;         ///< the code read now is compiled
        bool chosen = false;         ///< one of its parts has been compiled already
        bool last = false;           ///< the `#else` was read
    };
    using Tokens = std::span<const PpToken>;

    // --- Directives ------------------------------------------------------------
    /// True if the code read now is compiled.
    [[nodiscard]] bool active() const noexcept { return groups_.empty() || groups_.back().active; }
    /// The token that ends the line of token `at`.
    [[nodiscard]] std::size_t line_end(std::size_t at) const noexcept;
    /// Carries out the directive whose `#` is token `at`; returns the end of its line.
    std::size_t directive(std::size_t at);
    /// `#if`, `#elif`, `#else`, `#endif` and the others like them. False if it is none.
    bool conditional(std::string_view name, Tokens rest, SourceRange range);
    /// What `#if`, `#ifdef`... ask, for the directive `name` or the `#elif` of its kind.
    bool question(std::string_view name, Tokens rest, SourceRange range);
    void define(Tokens rest, SourceRange range);
    void undefine(Tokens rest, SourceRange range);
    void include(Tokens rest);
    /// Reads `NAME body`, `NAME(a, b) body`... into a macro; nullopt if it is not correct.
    std::optional<Macro> read_macro(Tokens definition);
    /// Finds the parameters in the body and checks `#`, `##` and `__VA_OPT__`. False if one is misplaced.
    bool check_body(Macro& macro);
    /// The macros that cppi or a header define, one in each line.
    void define_all(std::string_view definitions, Macro::Origin origin);
    /// Reports the use of a feature that the standard does not have or the game has locked.
    bool allow(Feature feature, SourceRange range);
    /// With the preprocessor locked: reports each directive and each use of a macro of cppi.
    void report_locked();
    void report(Diagnostic diagnostic);
    /// True once there are so many mistakes that the rest is not read.
    [[nodiscard]] bool stop();

    // --- The text -------------------------------------------------------------
    /// Replaces the macros of the line that starts with token `at`; returns the end of the last line read.
    std::size_t line(std::size_t at);
    /// The column where the text goes on.
    [[nodiscard]] std::uint32_t column() const noexcept {
        return static_cast<std::uint32_t>(result_.text.size() - line_start_ + 1);
    }
    /// Copies the program up to byte `end`.
    void copy(std::uint32_t end);
    /// Leaves out the program up to byte `end`, but for the ends of its lines.
    void blank(std::uint32_t end);
    /// Writes what the macro used in tokens [first, after) became.
    void write(std::size_t first, std::size_t after, const std::vector<PpToken>& tokens);

    std::string_view source_;
    const Options& options_;
    PreprocessResult result_;
    PpLexer lexer_;
    std::vector<PpToken> tokens_;
    MacroExpander macros_;
    std::vector<Group> groups_;
    /// Bytes of the program that are already in the text, or left out.
    std::uint32_t done_ = 0;
    /// Errors among the first `counted_` diagnostics.
    std::size_t errors_ = 0;
    /// Diagnostics already counted.
    std::size_t counted_ = 0;
    /// Where the current line of the text starts.
    std::size_t line_start_ = 0;
    /// Where byte `done_` is in the program, if what a macro wrote has moved the rest of its line.
    std::optional<SourceLocation> moved_;
    /// The last token that a macro wrote, if nothing was written after it.
    std::optional<PpToken> last_written_;
};

// =============================================================================
// Directives
// =============================================================================

void Run::report(Diagnostic diagnostic) {
    result_.diagnostics.push_back(std::move(diagnostic));
}

bool Run::stop() {
    for (; counted_ < result_.diagnostics.size(); ++counted_) {
        errors_ += result_.diagnostics[counted_].severity == Severity::Error ? 1U : 0U;
    }
    return errors_ >= Preprocessor::kMaxErrors || macros_.gave_up();
}

bool Run::allow(Feature feature, SourceRange range) {
    if (introduced_in(feature) > options_.standard) {
        report(DiagnosticFactory::feature_requires_standard(range, feature, options_.standard));
        return false;
    }
    if (options_.locked.contains(feature)) {
        report(DiagnosticFactory::feature_locked(range, feature));
        return false;
    }
    return true;
}

std::size_t Run::line_end(std::size_t at) const noexcept {
    while (tokens_[at].kind != PpKind::Newline && tokens_[at].kind != PpKind::End) {
        ++at;
    }
    return at;
}

std::size_t Run::directive(std::size_t at) {
    const std::size_t end = line_end(at);
    const Tokens all = Tokens(tokens_).subspan(at, end - at);
    const bool compiled = active();
    if (compiled && tokens_[at + 1].named("include")) {
        include(all.subspan(2));  // the line stays: the parser skips it
        return end;
    }
    copy(tokens_[at].begin);
    blank(tokens_[end].begin);
    if (all.size() == 1) {  // a lone `#` does nothing
        return end;
    }
    const PpToken& name = all[1];
    const Tokens rest = all.subspan(2);
    const SourceRange range{all.front().place.begin, all.back().place.end};
    if (conditional(name.text, rest, range) || !compiled) {
        return end;
    }
    if (name.text == "define") {
        define(rest, range);
    } else if (name.text == "undef") {
        undefine(rest, range);
    } else if (name.text == "error" || name.text == "warning") {
        const auto message = rest.empty() ? std::string_view{}
                                          : source_.substr(rest.front().begin, rest.back().end - rest.front().begin);
        report(DiagnosticFactory::directive_message(range, message,
                                                    name.text == "error" ? Severity::Error : Severity::Warning));
    } else if (name.text != "pragma" && name.text != "line") {
        report(DiagnosticFactory::unknown_directive(
            name.place, std::string(name.text),
            NameSuggester::closest(name.text, std::vector<std::string>(kDirectives.begin(), kDirectives.end()))));
    }
    return end;
}

bool Run::question(std::string_view name, Tokens rest, SourceRange range) {
    if (name == "if" || name == "elif") {
        return ConditionEvaluator(macros_, result_.diagnostics, options_.standard)
            .holds(std::vector<PpToken>(rest.begin(), rest.end()), name, range);
    }
    if (rest.size() != 1 || rest.front().kind != PpKind::Identifier) {
        report(DiagnosticFactory::invalid_directive(range, name));
        return false;
    }
    const bool defined = macros_.find(rest.front().text) != nullptr || rest.front().text == "__has_include" ||
                         rest.front().text == "__has_cpp_attribute";
    return defined == (name == "ifdef" || name == "elifdef");
}

bool Run::conditional(std::string_view name, Tokens rest, SourceRange range) {
    if (name == "if" || name == "ifdef" || name == "ifndef") {
        Group group;
        group.range = range;
        group.directive = name;
        group.outer = active();
        group.active = group.chosen = group.outer && question(name, rest, range);
        groups_.push_back(group);
        return true;
    }
    const bool other = name == "elif" || name == "elifdef" || name == "elifndef";
    if (!other && name != "else" && name != "endif") {
        return false;
    }
    if (groups_.empty() || (groups_.back().last && name != "endif")) {
        report(DiagnosticFactory::unmatched_directive(range, name));
        return true;
    }
    if (name == "endif") {
        groups_.pop_back();
        return true;
    }
    Group& group = groups_.back();
    group.last = name == "else";
    group.active = false;
    if (!group.outer || (name.starts_with("elif") && name != "elif" && !allow(Feature::Elifdef, range))) {
        return true;
    }
    if (!group.chosen) {
        group.active = group.chosen = group.last || question(name, rest, range);
    }
    return true;
}

std::optional<Macro> Run::read_macro(Tokens definition) {
    Macro macro;
    std::size_t i = 1;  // after the name
    const auto is = [&](std::string_view symbol) { return i < definition.size() && definition[i].is(symbol); };
    if (is("(") && !definition[i].space) {
        macro.function = true;
        ++i;
        while (!is(")") || !macro.parameters.empty()) {
            if (is("...")) {
                macro.variadic = true;
                if (!allow(Feature::VariadicMacros, definition[i].place)) {
                    return std::nullopt;
                }
                macro.parameters.emplace_back("__VA_ARGS__");
            } else if (i < definition.size() && definition[i].kind == PpKind::Identifier &&
                       !definition[i].named("__VA_ARGS__") && !definition[i].named("__VA_OPT__") &&
                       std::ranges::find(macro.parameters, definition[i].text) == macro.parameters.end()) {
                macro.parameters.push_back(definition[i].text);
            } else {
                return std::nullopt;
            }
            ++i;
            if (is(")")) {
                break;
            }
            if (!is(",") || macro.variadic) {
                return std::nullopt;
            }
            ++i;
        }
        ++i;
    }
    macro.body.assign(definition.begin() + static_cast<std::ptrdiff_t>(std::min(i, definition.size())),
                      definition.end());
    return check_body(macro) ? std::optional<Macro>(std::move(macro)) : std::nullopt;
}

bool Run::check_body(Macro& macro) {
    const auto& body = macro.body;
    std::optional<std::size_t> optional_end;  // the `)` of the `__VA_OPT__` being read
    macro.parameter_of.resize(body.size());
    for (std::size_t i = 0; i < body.size(); ++i) {
        const PpToken& token = body[i];
        const auto parameter = std::ranges::find(macro.parameters, token.text);
        if (token.kind == PpKind::Identifier && parameter != macro.parameters.end()) {
            macro.parameter_of[i] = static_cast<std::size_t>(parameter - macro.parameters.begin());
            continue;
        }
        if (token.named("__VA_ARGS__")) {
            return false;
        }
        if (token.named("__VA_OPT__")) {
            if (!macro.variadic || optional_end || i + 1 == body.size() || !body[i + 1].is("(")) {
                return false;
            }
            if (!allow(Feature::VaOpt, token.place)) {
                return false;
            }
            std::size_t depth = 1;
            std::size_t close = i + 2;
            for (; close < body.size(); ++close) {
                depth += body[close].is("(") ? 1U : 0U;
                depth -= body[close].is(")") ? 1U : 0U;
                if (depth == 0) {
                    break;
                }
            }
            if (close == body.size()) {
                return false;
            }
            optional_end = close;
            continue;
        }
        if (optional_end == i) {
            optional_end.reset();
            continue;
        }
        if (token.is("##")) {
            // It needs something at both sides, also inside the parentheses of `__VA_OPT__`.
            const bool starts =
                i == 0 || (optional_end && i >= 2 && body[i - 1].is("(") && body[i - 2].named("__VA_OPT__"));
            if (starts || i + 1 == body.size() || optional_end == i + 1) {
                return false;
            }
        }
        if (macro.function && token.is("#")) {
            const bool names_parameter =
                i + 1 < body.size() && body[i + 1].kind == PpKind::Identifier &&
                (body[i + 1].named("__VA_OPT__") ||
                 std::ranges::find(macro.parameters, body[i + 1].text) != macro.parameters.end());
            if (!names_parameter) {
                return false;
            }
        }
    }
    return true;
}

void Run::define(Tokens rest, SourceRange range) {
    const std::size_t reported = result_.diagnostics.size();
    const bool named = !rest.empty() && rest.front().kind == PpKind::Identifier;
    const std::string_view name = named ? rest.front().text : std::string_view{};
    const bool free = named && !is_predefined(name) && std::ranges::find(kReserved, name) == kReserved.end();
    auto macro = free ? read_macro(rest) : std::nullopt;
    if (!macro) {
        if (result_.diagnostics.size() == reported) {
            report(DiagnosticFactory::invalid_directive(range, "define"));
        }
        return;
    }
    const Macro* before = macros_.find(name);
    if (before != nullptr && before->origin == Macro::Origin::Program && !before->same_as(*macro)) {
        report(DiagnosticFactory::redefinition(rest.front().place, std::string(name)));
        return;
    }
    macros_.define(name, std::move(*macro));
}

void Run::undefine(Tokens rest, SourceRange range) {
    if (rest.size() != 1 || rest.front().kind != PpKind::Identifier || is_predefined(rest.front().text) ||
        std::ranges::find(kReserved, rest.front().text) != kReserved.end()) {
        report(DiagnosticFactory::invalid_directive(range, "undef"));
        return;
    }
    macros_.undefine(rest.front().text);
}

void Run::include(Tokens rest) {
    const auto close = std::ranges::find_if(rest, [](const PpToken& t) { return t.is(">"); });
    if (rest.empty() || !rest.front().is("<") || close == rest.end()) {
        return;
    }
    const auto name = source_.substr(rest.front().end, close->begin - rest.front().end);
    define_all(library::Headers::macros(name, macros_.find("NDEBUG") != nullptr), Macro::Origin::Header);
}

void Run::define_all(std::string_view definitions, Macro::Origin origin) {
    while (!definitions.empty()) {
        const std::size_t end = std::min(definitions.find('\n'), definitions.size());
        auto tokens = PpLexer(definitions.substr(0, end)).run();
        tokens.pop_back();  // the end
        const Macro* before = macros_.find(tokens.front().text);
        if (before == nullptr || before->origin != Macro::Origin::Program) {
            if (auto macro = read_macro(tokens)) {
                macro->origin = origin;
                macro->line = tokens.front().text == "__LINE__";
                macros_.define(tokens.front().text, std::move(*macro));
            }
        }
        definitions.remove_prefix(std::min(end + 1, definitions.size()));
    }
}

void Run::report_locked() {
    std::vector<Diagnostic> found;
    bool only_includes = true;
    std::size_t at = 0;
    while (found.size() < Preprocessor::kMaxErrors) {
        const std::size_t end = line_end(at);
        if (tokens_[at].is("#")) {
            found.push_back(DiagnosticFactory::feature_locked({tokens_[at].place.begin, tokens_[end - 1].place.end},
                                                              Feature::Preprocessor));
            only_includes = only_includes && tokens_[at + 1].named("include");
        } else {
            for (const PpToken& token : Tokens(tokens_).subspan(at, end - at)) {
                if (token.kind == PpKind::Identifier && is_predefined(token.text)) {
                    found.push_back(DiagnosticFactory::feature_locked(token.place, Feature::Preprocessor));
                    only_includes = false;
                }
            }
        }
        if (tokens_[end].kind == PpKind::End) {
            break;
        }
        at = end + 1;
    }
    if (!only_includes) {  // those are checked with the rest of the program
        result_.diagnostics = std::move(found);
    }
}

// =============================================================================
// The text
// =============================================================================

void Run::copy(std::uint32_t end) {
    if (end == done_) {
        return;
    }
    const auto copied = source_.substr(done_, end - done_);
    if (moved_) {
        const std::size_t length = std::min(copied.find('\n'), copied.size());
        result_.map.add_copy({moved_->line, column()}, static_cast<std::uint32_t>(length), moved_->column);
    }
    moved_.reset();
    if (const std::size_t last = copied.rfind('\n'); last != std::string_view::npos) {
        line_start_ = result_.text.size() + last + 1;
    }
    result_.text.append(copied);
    done_ = end;
    last_written_.reset();
}

void Run::blank(std::uint32_t end) {
    const auto lines = std::ranges::count(source_.substr(done_, end - done_), '\n');
    if (lines > 0) {
        result_.text.append(static_cast<std::size_t>(lines), '\n');
        line_start_ = result_.text.size();
    }
    moved_.reset();
    done_ = end;
    last_written_.reset();
}

void Run::write(std::size_t first, std::size_t after, const std::vector<PpToken>& tokens) {
    std::string& text = result_.text;
    const PpToken& name = tokens_[first];
    const PpToken& close = tokens_[after - 1];
    // What is next to the macro must not become one token with what it writes.
    const bool touches = first > 0 && tokens_[first - 1].end == name.begin;
    std::optional<PpToken> before = last_written_ && done_ == name.begin ? last_written_
                                    : touches                            ? std::optional(tokens_[first - 1])
                                                                         : std::nullopt;
    copy(name.begin);
    const SourceRange use{name.place.begin, close.place.end};
    for (const PpToken& token : tokens) {
        if (before && (token.space || PpLexer::meet(*before, token))) {
            text.push_back(' ');
        }
        SourceMap::Piece piece;
        piece.at = {name.place.begin.line, column()};
        piece.length = static_cast<std::uint32_t>(token.text.size());
        piece.offset = static_cast<std::uint32_t>(text.size());
        piece.place = token.place;
        piece.use = use;
        piece.written = token.written;
        result_.map.add_piece(piece);
        text.append(token.text);
        std::replace(text.end() - static_cast<std::ptrdiff_t>(token.text.size()), text.end(), '\n', ' ');
        before = token;
    }
    const PpToken& next = tokens_[after];
    const bool touched = next.begin == close.end && next.kind != PpKind::Newline && next.kind != PpKind::End;
    if (tokens.empty() || (touched && PpLexer::meet(tokens.back(), next))) {
        text.push_back(' ');
    }
    const auto lines = std::ranges::count(source_.substr(name.begin, close.end - name.begin), '\n');
    done_ = close.end;
    moved_ = close.place.end;
    last_written_ = tokens.empty() ? std::nullopt : std::optional(tokens.back());
    if (lines > 0) {
        // What follows is in the line, and in the column, that it has in the program.
        text.append(static_cast<std::size_t>(lines), '\n');
        line_start_ = text.size();
        text.append(close.place.end.column - 1, ' ');
        moved_.reset();
        last_written_.reset();
    }
}

std::size_t Run::line(std::size_t at) {
    while (tokens_[at].kind != PpKind::Newline && tokens_[at].kind != PpKind::End && !macros_.gave_up()) {
        if (tokens_[at].kind == PpKind::Identifier && macros_.find(tokens_[at].text) != nullptr) {
            std::vector<PpToken> out;
            if (const std::size_t after = macros_.expand(tokens_, at, out); after != at) {
                write(at, after, out);
                at = after;
                continue;
            }
        }
        ++at;
    }
    return at;
}

PreprocessResult Run::run() {
    tokens_ = lexer_.run();
    if (options_.locked.contains(Feature::Preprocessor)) {
        report_locked();
        result_.text = source_;
        return std::move(result_);
    }
    result_.text.reserve(source_.size());
    define_all("__LINE__ 0\n__FILE__ \"main.cpp\"\n", Macro::Origin::Cppi);
    define_all(macros_.keep("__cplusplus " + std::string(version_of(options_.standard))), Macro::Origin::Cppi);
    std::size_t at = 0;
    while (!stop()) {
        if (tokens_[at].is("#")) {
            at = directive(at);
        } else if (active()) {
            at = line(at);
        } else {
            at = line_end(at);
            blank(tokens_[at].begin);
        }
        if (tokens_[at].kind == PpKind::End) {
            for (const Group& group : groups_) {
                report(DiagnosticFactory::unterminated_conditional(group.range, group.directive));
            }
            break;
        }
        ++at;  // the end of the line, which is copied with what follows
    }
    copy(static_cast<std::uint32_t>(source_.size()));
    return std::move(result_);
}

}  // namespace

bool PreprocessResult::ok() const noexcept {
    return std::ranges::none_of(diagnostics, [](const Diagnostic& d) { return d.severity == Severity::Error; });
}

PreprocessResult Preprocessor::process(std::string_view source) const {
    // Most programs have no directives, and then no macros but those of cppi.
    if (source.find('#') == std::string_view::npos && source.find("__") == std::string_view::npos) {
        PreprocessResult result;
        result.text = source;
        return result;
    }
    return Run(source, *options_).run();
}

}  // namespace cppi::parse
