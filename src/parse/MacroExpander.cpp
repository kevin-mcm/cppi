/// @file MacroExpander.cpp
/// @brief Implementation of MacroExpander.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/MacroExpander.hpp"

#include "parse/PpLexer.hpp"
#include "support/DiagnosticFactory.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

namespace cppi::parse {

using detail::DiagnosticFactory;

namespace {

/// The range from the first of the two places to the last.
SourceRange hull(SourceRange a, SourceRange b) noexcept {
    const auto before = [](SourceLocation x, SourceLocation y) {
        return std::tie(x.line, x.column) < std::tie(y.line, y.column);
    };
    return {before(b.begin, a.begin) ? b.begin : a.begin, before(a.end, b.end) ? b.end : a.end};
}

/// The `)` that closes the `(` at `open`, or `end`.
std::size_t closing(const std::vector<PpToken>& tokens, std::size_t open, std::size_t end) noexcept {
    std::size_t depth = 0;
    for (std::size_t i = open; i < end; ++i) {
        if (tokens[i].is("(")) {
            ++depth;
        } else if (tokens[i].is(")") && --depth == 0) {
            return i;
        }
    }
    return end;
}

}  // namespace

bool Macro::same_as(const Macro& other) const {
    return function == other.function && variadic == other.variadic && parameters == other.parameters &&
           std::ranges::equal(body, other.body, [&](const PpToken& a, const PpToken& b) {
               // White space counts between two tokens, however much there is.
               return a.text == b.text && (a.space == b.space || &a == body.data());
           });
}

Macro* MacroExpander::find(std::string_view name) {
    const auto it = macros_.find(name);
    return it == macros_.end() ? nullptr : &it->second;
}

void MacroExpander::define(std::string_view name, Macro macro) {
    macros_.insert_or_assign(name, std::move(macro));
}

void MacroExpander::undefine(std::string_view name) {
    macros_.erase(name);
}

std::string_view MacroExpander::keep(std::string text) {
    return texts_.emplace_back(std::move(text));
}

bool MacroExpander::count(std::size_t tokens) {
    written_ += tokens;
    if (written_ > kMaxTokens && !gave_up_) {
        diagnostics_->push_back(DiagnosticFactory::expansion_too_large(use_, kMaxTokens));
        gave_up_ = true;
    }
    return !gave_up_;
}

// =============================================================================
// Reading
// =============================================================================

void MacroExpander::close() {
    if (contexts_.back().macro != nullptr) {
        --contexts_.back().macro->open;
    }
    contexts_.pop_back();
}

void MacroExpander::skip_nothing() {
    while (contexts_.size() > floor_) {
        Context& context = contexts_.back();
        if (context.next == context.tokens.size()) {
            close();
        } else if (context.tokens[context.next].kind == PpKind::Nothing) {
            space_ = space_ || context.tokens[context.next].space;
            ++context.next;
        } else {
            return;
        }
    }
}

std::size_t MacroExpander::ahead(const Context& context) noexcept {
    std::size_t i = context.next;
    while (i < context.tokens.size() && context.tokens[i].kind == PpKind::Newline) {
        ++i;
        if (i < context.tokens.size() && context.tokens[i].is("#")) {
            return context.tokens.size();
        }
    }
    return i;
}

PpToken MacroExpander::take() {
    Context& context = contexts_.back();
    const std::size_t at = ahead(context);
    if (at >= context.tokens.size() || context.tokens[at].kind == PpKind::End) {
        return {};
    }
    PpToken token = context.tokens[at];
    token.space =
        std::exchange(space_, false) || token.space || at != context.next;  // the end of a line is white space
    context.next = at + 1;
    if (token.kind == PpKind::Identifier && !token.painted) {
        const Macro* macro = find(token.text);
        token.painted = macro != nullptr && macro->open > 0;
    }
    return token;
}

bool MacroExpander::call_follows() {
    skip_nothing();
    const Context& context = contexts_.back();
    const std::size_t at = ahead(context);
    return at < context.tokens.size() && context.tokens[at].is("(");
}

std::size_t MacroExpander::expand(std::span<const PpToken> tokens, std::size_t at, std::vector<PpToken>& out) {
    use_ = tokens[at].place;
    space_ = false;
    contexts_.push_back(Context{tokens, at + 1, {}, nullptr});
    const std::size_t floor = std::exchange(floor_, contexts_.size());
    Macro* macro = find(tokens[at].text);
    std::size_t after = at;
    if (macro != nullptr && (!macro->function || call_follows())) {
        open(tokens[at], *macro);
        replace(out, true);
        while (contexts_.size() > floor_) {  // a mistake leaves them open
            close();
        }
        after = contexts_.back().next;
    }
    contexts_.pop_back();
    floor_ = floor;
    return after;
}

std::vector<PpToken> MacroExpander::expand_all(std::vector<PpToken> tokens) {
    std::vector<PpToken> out;
    if (contexts_.empty() && !tokens.empty()) {  // a condition, not an argument
        use_ = hull(tokens.front().place, tokens.back().place);
    }
    if (depth_ == kMaxNesting) {
        diagnostics_->push_back(DiagnosticFactory::nesting_too_deep(use_, kMaxNesting));
        gave_up_ = true;
    }
    if (gave_up_) {
        return out;
    }
    ++depth_;
    Context context;
    context.owned = std::move(tokens);
    context.tokens = context.owned;
    contexts_.push_back(std::move(context));
    const std::size_t floor = std::exchange(floor_, contexts_.size());
    const bool space = std::exchange(space_, false);
    replace(out, false);
    while (contexts_.size() >= floor_) {
        close();
    }
    space_ = space;
    floor_ = floor;
    --depth_;
    return out;
}

void MacroExpander::replace(std::vector<PpToken>& out, bool one_use) {
    while (!gave_up_) {
        skip_nothing();
        if (one_use && contexts_.size() == floor_) {
            return;
        }
        const PpToken token = take();
        if (token.kind == PpKind::End) {
            return;
        }
        Macro* macro = token.kind == PpKind::Identifier && !token.painted ? find(token.text) : nullptr;
        if (macro == nullptr || (macro->function && !call_follows())) {
            out.push_back(token);
            continue;
        }
        open(token, *macro);
    }
}

void MacroExpander::open(const PpToken& name, Macro& macro) {
    SourceRange use = name.place;
    std::vector<Argument> arguments;
    if (macro.function && !collect(name, macro, arguments, use)) {
        return;
    }
    Context context;
    if (macro.line) {
        PpToken line = name;
        line.kind = PpKind::Number;
        line.text = keep(std::to_string(name.place.begin.line));
        line.written = true;
        context.owned.push_back(line);
    } else {
        context.owned = substitute(macro, 0, macro.body.size(), arguments, use);
    }
    if (!count(context.owned.size())) {
        return;
    }
    if (context.owned.empty()) {
        context.owned.emplace_back().kind = PpKind::Nothing;
    }
    context.owned.front().space = name.space;
    context.tokens = context.owned;
    context.macro = &macro;
    ++macro.open;
    contexts_.push_back(std::move(context));
}

bool MacroExpander::collect(const PpToken& name, const Macro& macro, std::vector<Argument>& arguments,
                            SourceRange& use) {
    (void)take();  // the "("
    std::size_t depth = 0;
    arguments.emplace_back();
    while (true) {
        skip_nothing();
        const PpToken token = take();
        if (token.kind == PpKind::End) {
            diagnostics_->push_back(DiagnosticFactory::unclosed_macro_call(name.place, name.text));
            return false;
        }
        if (token.is(")")) {
            if (depth == 0) {
                use = hull(name.place, token.place);
                break;
            }
            --depth;
        } else if (token.is("(")) {
            if (++depth > kMaxNesting) {
                diagnostics_->push_back(DiagnosticFactory::nesting_too_deep(use_, kMaxNesting));
                gave_up_ = true;
                return false;
            }
        } else if (token.is(",") && depth == 0 &&
                   (!macro.variadic || arguments.size() != macro.parameters.size())) {  // `...` takes the rest
            arguments.emplace_back();
            continue;
        }
        arguments.back().written.push_back(token);
    }
    if (macro.parameters.empty() && arguments.size() == 1 && arguments.front().written.empty()) {
        arguments.clear();  // `NAME()`
    }
    const std::size_t needed = macro.parameters.size() - (macro.variadic ? 1 : 0);
    if (macro.variadic && arguments.size() == needed) {
        arguments.emplace_back();  // nothing for `...`
    }
    if (arguments.size() != macro.parameters.size()) {
        diagnostics_->push_back(
            DiagnosticFactory::argument_count_mismatch(use, std::string(name.text), needed, arguments.size()));
        return false;
    }
    return true;
}

// =============================================================================
// Writing
// =============================================================================

const std::vector<PpToken>& MacroExpander::expanded(Argument& argument) {
    if (argument.expanded) {
        return *argument.expanded;
    }
    const bool fits = count(argument.written.size());
    return argument.expanded.emplace(fits ? expand_all(argument.written) : std::vector<PpToken>{});
}

std::vector<PpToken> MacroExpander::substitute(const Macro& macro, std::size_t from, std::size_t to,
                                               std::vector<Argument>& arguments, SourceRange use) {
    const auto joins = [&](std::size_t i) { return i < to && macro.body[i].is("##"); };
    std::vector<PpToken> out;
    bool pasting = false;  // the last token was a `##`
    for (std::size_t i = from; i < to && !gave_up_; ++i) {
        const PpToken& token = macro.body[i];
        if (token.is("##")) {
            pasting = true;
            continue;
        }
        const bool spelled = macro.function && token.is("#");
        if (spelled) {
            ++i;
        }
        const auto parameter = macro.parameter_of[i];
        std::vector<PpToken> piece;
        if (parameter) {
            Argument& argument = arguments[*parameter];
            piece = spelled || pasting || joins(i + 1) ? argument.written : expanded(argument);
        } else if (macro.variadic && macro.body[i].named("__VA_OPT__")) {
            const std::size_t close = closing(macro.body, i + 1, to);
            if (!expanded(arguments.back()).empty()) {
                piece = substitute(macro, i + 2, close, arguments, use);
            }
            i = close;
        } else {
            piece.push_back(token);
            piece.front().place = use;
            piece.front().written = true;
        }
        if (spelled) {
            piece = {spell(piece, use)};
        }
        if (piece.empty()) {
            piece.emplace_back().kind = PpKind::Nothing;
        }
        piece.front().space = token.space;
        auto rest = piece.begin();
        if (std::exchange(pasting, false)) {
            if (macro.variadic && parameter == macro.parameters.size() - 1 && out.back().is(",")) {
                // Compilers take away the comma of `, ## __VA_ARGS__` when there are no more arguments.
                if (piece.front().kind == PpKind::Nothing) {
                    out.pop_back();
                }
            } else if (paste(out.back(), piece.front(), use)) {
                ++rest;
            }
        }
        out.insert(out.end(), rest, piece.end());
    }
    return out;
}

PpToken MacroExpander::spell(const std::vector<PpToken>& tokens, SourceRange use) {
    std::string text(1, '"');
    bool space = false;
    for (const PpToken& token : tokens) {
        space = space || token.space;
        if (token.kind == PpKind::Nothing) {
            continue;
        }
        if (std::exchange(space, false) && text.size() > 1) {
            text.push_back(' ');
        }
        const bool literal = token.kind == PpKind::String || token.kind == PpKind::Character;
        for (const char c : token.text) {
            if (c == '\n') {
                text.append("\\n");
                continue;
            }
            if (literal && (c == '"' || c == '\\')) {
                text.push_back('\\');
            }
            text.push_back(c);
        }
    }
    // A lone `\` at the end would take the quote with it.
    const std::size_t last = text.find_last_not_of('\\');
    if ((text.size() - last) % 2 == 0) {
        text.pop_back();
    }
    text.push_back('"');
    PpToken out;
    out.kind = PpKind::String;
    out.text = keep(std::move(text));
    out.place = use;
    out.written = true;
    return out;
}

bool MacroExpander::paste(PpToken& left, const PpToken& right, SourceRange use) {
    if (right.kind == PpKind::Nothing) {
        return true;
    }
    if (left.kind == PpKind::Nothing) {
        const bool space = left.space;
        left = right;
        left.space = space;
        return true;
    }
    std::string text(left.text);
    text.append(right.text);
    const bool comment = text.starts_with("//") || text.starts_with("/*");
    const PpLexer::Read read = PpLexer::read(text);
    if (comment || read.length != text.size() || read.kind == PpKind::Other) {
        diagnostics_->push_back(DiagnosticFactory::invalid_paste(use, left.text, right.text));
        return false;
    }
    left.kind = read.kind;
    left.text = keep(std::move(text));
    left.place = use;
    left.written = true;
    left.painted = false;
    return true;
}

}  // namespace cppi::parse
