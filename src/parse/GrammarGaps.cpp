/// @file GrammarGaps.cpp
/// @brief Implementation of GrammarGaps.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/GrammarGaps.hpp"

#include "parse/PpLexer.hpp"
#include "parse/PpToken.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace cppi::parse {

namespace {

using Tokens = std::span<const PpToken>;

/// The token after the template arguments that start with the `<` of token `at`.
std::size_t after_arguments(Tokens tokens, std::size_t at) {
    int open = 0;
    int parentheses = 0;
    for (; at < tokens.size(); ++at) {
        const PpToken& token = tokens[at];
        if (token.is("(")) {
            ++parentheses;
        } else if (token.is(")")) {
            --parentheses;
        } else if (parentheses == 0 && token.is("<")) {
            ++open;
        } else if (parentheses == 0 && (token.is(">") || token.is(">>"))) {
            open -= static_cast<int>(token.text.size());
            if (open <= 0) {
                return at + 1;
            }
        } else if (token.is(";") || token.is("{") || token.is("}")) {
            break;
        }
    }
    return tokens.size();
}

/// The token after the name `a::b<int>::c` that starts at token `at`; `at` itself if it has no `::`.
std::size_t after_qualified_name(Tokens tokens, std::size_t at) {
    bool qualified = at < tokens.size() && tokens[at].is("::");
    std::size_t next = qualified ? at + 1 : at;
    while (next < tokens.size() && tokens[next].kind == PpKind::Identifier) {
        next += tokens[next].named("template") ? std::size_t{2} : std::size_t{1};
        if (next < tokens.size() && tokens[next].is("<")) {
            next = after_arguments(tokens, next);
        }
        if (next >= tokens.size() || !tokens[next].is("::")) {
            return qualified ? next : at;
        }
        qualified = true;
        ++next;
    }
    return at;
}

}  // namespace

std::optional<std::string> GrammarGaps::fill(std::string_view source) {
    if (source.find("typename") == std::string_view::npos) {
        return std::nullopt;
    }
    PpLexer lexer(source);
    std::vector<PpToken> tokens = lexer.run();
    std::erase_if(tokens, [](const PpToken& token) { return token.kind == PpKind::Newline; });
    std::optional<std::string> filled;
    for (std::size_t i = 1; i < tokens.size(); ++i) {
        // `typename T::type()` creates a value: the grammar only knows the word in declarations.
        if (!tokens[i].named("typename") || tokens[i - 1].is("<")) {
            continue;
        }
        const std::size_t next = after_qualified_name(tokens, i + 1);
        if (next == i + 1 || next >= tokens.size() || !(tokens[next].is("(") || tokens[next].is("{"))) {
            continue;
        }
        if (!filled) {
            filled = std::string(source);
        }
        std::fill(filled->begin() + tokens[i].begin, filled->begin() + tokens[i].end, ' ');
    }
    return filled;
}

}  // namespace cppi::parse
