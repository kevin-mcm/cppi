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
#include <set>
#include <span>
#include <utility>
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

/// The names that the program declares after `template <...>`, and some others of the same line: of
/// these, `name < a && b > (c)` can be a template with its arguments.
std::set<std::string_view> template_names(Tokens tokens) {
    std::set<std::string_view> names{"bool_constant", "conditional",       "conditional_t", "enable_if",
                                     "enable_if_t",   "integral_constant", "void_t"};
    for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
        if (!tokens[i].named("template") || !tokens[i + 1].is("<")) {
            continue;
        }
        for (i = after_arguments(tokens, i + 1); i < tokens.size(); ++i) {
            if (tokens[i].is("(") || tokens[i].is("{") || tokens[i].is(";") || tokens[i].is("=")) {
                break;
            }
            if (tokens[i].kind == PpKind::Identifier) {
                names.insert(tokens[i].text);
            }
        }
    }
    return names;
}

/// The program, as the grammar will read it.
class Filler {
public:
    explicit Filler(std::string_view source) : source_(source), lexer_(source), tokens_(lexer_.run()) {
        std::erase_if(tokens_, [](const PpToken& token) { return token.kind == PpKind::Newline; });
    }

    /// `enum class [[nodiscard]] Crop { Corn, Wheat [[deprecated]] = 3 };`, without its attributes.
    void enum_attributes() {
        bool in_enum = false;
        for (std::size_t i = 0; i + 1 < tokens_.size(); ++i) {
            if (tokens_[i].named("enum")) {
                in_enum = true;
            } else if (tokens_[i].is("}") || tokens_[i].is(";")) {
                in_enum = false;
            } else if (in_enum && tokens_[i].is("[") && tokens_[i + 1].is("[")) {
                const std::size_t first = i;
                while (i + 1 < tokens_.size() && !(tokens_[i].is("]") && tokens_[i + 1].is("]"))) {
                    ++i;
                }
                if (i + 1 < tokens_.size()) {
                    blank(tokens_[first], tokens_[++i]);
                }
            }
        }
    }

    /// `using Skills::operator()...;`, without its `...`.
    void used_packs() {
        for (std::size_t i = 0; i < tokens_.size(); ++i) {
            if (!tokens_[i].named("using")) {
                continue;
            }
            while (i + 1 < tokens_.size() && !tokens_[i].is(";") && !tokens_[i].is("=")) {
                ++i;
            }
            if (tokens_[i].is(";") && tokens_[i - 1].is("...")) {
                blank(tokens_[i - 1], tokens_[i - 1]);
            }
        }
    }

    /// `typename T::type()` creates a value: the grammar only knows the word in declarations.
    void created_values() {
        for (std::size_t i = 1; i < tokens_.size(); ++i) {
            if (!tokens_[i].named("typename") || tokens_[i - 1].is("<")) {
                continue;
            }
            const std::size_t next = after_qualified_name(tokens_, i + 1);
            if (next != i + 1 && next < tokens_.size() && (tokens_[next].is("(") || tokens_[next].is("{"))) {
                blank(tokens_[i], tokens_[i]);
            }
        }
    }

    /// `box.template as<int>()`: without the word, the grammar reads the member and its arguments.
    void member_templates() {
        for (std::size_t i = 1; i < tokens_.size(); ++i) {
            if (tokens_[i].named("template") && (tokens_[i - 1].is(".") || tokens_[i - 1].is("->"))) {
                blank(tokens_[i], tokens_[i]);
            }
        }
    }

    /// `new const Cow(3)`: the grammar has no `const` there.
    void new_constants() {
        for (std::size_t i = 1; i < tokens_.size(); ++i) {
            if (tokens_[i].named("const") && tokens_[i - 1].named("new")) {
                blank(tokens_[i], tokens_[i]);
            }
        }
    }

    /// `template <class T, class U = const T*>`: of the type, the grammar only reads `T`.
    void default_types() {
        for (std::size_t i = 1; i < tokens_.size(); ++i) {
            if (!tokens_[i].is("<") || !tokens_[i - 1].named("template")) {
                continue;
            }
            const std::size_t end = after_arguments(tokens_, i);
            int open = 0;
            bool is_type = false;  // the parameter is a `class` or `typename`
            bool value = false;    // after its `=`
            for (++i; i + 1 < end; ++i) {
                const PpToken& token = tokens_[i];
                if (token.is("<") || token.is("(")) {
                    ++open;
                } else if (token.is(">") || token.is(">>") || token.is(")")) {
                    open -= static_cast<int>(token.text.size());
                } else if (open == 0 && token.is(",")) {
                    is_type = value = false;
                } else if (open == 0 && !value && (token.named("class") || token.named("typename"))) {
                    is_type = true;
                } else if (open == 0 && token.is("=")) {
                    value = is_type;
                } else if (open == 0 && value &&
                           (token.named("const") || token.is("*") || token.is("&") || token.is("&&"))) {
                    blank(token, token);
                }
            }
        }
    }

    /// `if (unsigned(x) > 5)`: where a declaration can be, the grammar takes the word for the beginning of one.
    /// With another letter it is a name, and the converter takes the word from the program.
    void sized_casts() {
        int open = 0;
        for (std::size_t i = 1; i + 2 < tokens_.size(); ++i) {
            const PpToken& token = tokens_[i];
            const PpToken& before = tokens_[i - 1];
            if (before.is("(")) {
                ++open;
            } else if (before.is(")")) {
                --open;
            } else if (before.is("{") || before.is("}")) {
                open = 0;
            }
            const bool type =
                token.named("short") || token.named("long") || token.named("unsigned") || token.named("signed");
            if (!type || !tokens_[i + 1].is("(") || tokens_[i + 2].is("*") || tokens_[i + 2].is("&")) {
                continue;
            }
            const bool condition = before.is("(") && i > 1 &&
                                   (tokens_[i - 2].named("if") || tokens_[i - 2].named("while") ||
                                    tokens_[i - 2].named("switch") || tokens_[i - 2].named("constexpr"));
            if (condition || (before.is(";") && open > 0)) {
                write(token, '_');
            }
        }
    }

    /// `i < n && v[i] > -1` and `a < b || c > (d)`: the grammar takes `i<n && v[i]>` for a template and
    /// its arguments. With `>`, which has the same precedence, it reads two comparisons. The converter
    /// takes the operator from the program, where it is still `<`.
    void comparisons() {
        const auto names = template_names(tokens_);
        for (std::size_t i = 1; i < tokens_.size(); ++i) {
            const PpToken& name = tokens_[i - 1];
            const bool qualified = i > 1 && (tokens_[i - 2].is("::") || tokens_[i - 2].named("template"));
            if (tokens_[i].is("<") && name.kind == PpKind::Identifier && !qualified && !names.contains(name.text) &&
                compares(i)) {
                write(tokens_[i], '>');
            }
        }
    }

    /// The result, or nullopt if nothing had to be written.
    [[nodiscard]] std::optional<std::string> take() { return std::move(filled_); }

private:
    /// True if what follows the `<` of token `at` joins two conditions before a `>` that the grammar
    /// would take for its pair, because of what comes after.
    [[nodiscard]] bool compares(std::size_t at) const {
        int open = 0;
        bool joins = false;
        for (++at; at + 1 < tokens_.size(); ++at) {
            const PpToken& token = tokens_[at];
            if (token.is("(") || token.is("[")) {
                ++open;
            } else if (token.is(")") || token.is("]")) {
                --open;
            } else if (open == 0 && token.is(">")) {
                const PpToken& next = tokens_[at + 1];
                return joins && (next.is("-") || next.is("+") || next.is("*") || next.is("&") || next.is("("));
            } else if (open == 0 && (token.is("&&") || token.is("||") || token.named("and") || token.named("or"))) {
                joins = true;
            }
            if (open < 0 || token.is(";") || token.is("{") || token.is("}") || (open == 0 && token.is("<"))) {
                break;
            }
        }
        return false;
    }

    void blank(const PpToken& first, const PpToken& last) {
        std::string& text = filled();
        std::fill(text.begin() + first.begin, text.begin() + last.end, ' ');
    }

    void write(const PpToken& token, char c) { filled()[token.begin] = c; }

    std::string& filled() {
        if (!filled_) {
            filled_ = std::string(source_);
        }
        return *filled_;
    }

    std::string_view source_;
    PpLexer lexer_;
    std::vector<PpToken> tokens_;
    std::optional<std::string> filled_;
};

}  // namespace

std::optional<std::string> GrammarGaps::fill(std::string_view source) {
    const auto has = [&](std::string_view text) { return source.find(text) != std::string_view::npos; };
    const bool enums = has("[[") && has("enum");
    const bool packs = has("...") && has("using");
    const bool values = has("typename");
    const bool comparisons = has("<") && has(">") && (has("&&") || has("||") || has("and") || has("or"));
    const bool templates = has("template");
    const bool constants = has("new") && has("const");
    const bool casts = has("signed") || has("long") || has("short");
    if (!enums && !packs && !values && !comparisons && !templates && !constants && !casts) {
        return std::nullopt;
    }
    Filler filler(source);
    if (enums) {
        filler.enum_attributes();
    }
    if (packs) {
        filler.used_packs();
    }
    if (values) {
        filler.created_values();
    }
    if (comparisons) {
        filler.comparisons();
    }
    if (templates) {
        filler.member_templates();
        filler.default_types();
    }
    if (constants) {
        filler.new_constants();
    }
    if (casts) {
        filler.sized_casts();
    }
    return filler.take();
}

}  // namespace cppi::parse
