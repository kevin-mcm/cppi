/// @file ConditionEvaluator.cpp
/// @brief Implementation of ConditionEvaluator.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/ConditionEvaluator.hpp"

#include "library/Headers.hpp"
#include "parse/EscapeDecoder.hpp"
#include "parse/IntegerLiteralParser.hpp"
#include "support/CheckedArithmetic.hpp"
#include "support/DiagnosticFactory.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <string>
#include <utility>

namespace cppi::parse {

using detail::CheckedArithmetic;
using detail::DiagnosticFactory;

namespace {

/// How tightly each operator binds.
int precedence_of(std::string_view op) noexcept {
    constexpr std::array<std::pair<std::string_view, int>, 18> kOperators{{{"||", 1},
                                                                           {"&&", 2},
                                                                           {"|", 3},
                                                                           {"^", 4},
                                                                           {"&", 5},
                                                                           {"==", 6},
                                                                           {"!=", 6},
                                                                           {"<", 7},
                                                                           {">", 7},
                                                                           {"<=", 7},
                                                                           {">=", 7},
                                                                           {"<<", 8},
                                                                           {">>", 8},
                                                                           {"+", 9},
                                                                           {"-", 9},
                                                                           {"*", 10},
                                                                           {"/", 10},
                                                                           {"%", 10}}};
    const auto* const found = std::ranges::find(kOperators, op, &std::pair<std::string_view, int>::first);
    return found == kOperators.end() ? 0 : found->second;
}

/// The symbol of an operator written with letters ("" if `name` is not one).
std::string_view symbol_of(std::string_view name) noexcept {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 8> kNames{{{"and", "&&"},
                                                                                   {"or", "||"},
                                                                                   {"not", "!"},
                                                                                   {"not_eq", "!="},
                                                                                   {"bitand", "&"},
                                                                                   {"bitor", "|"},
                                                                                   {"xor", "^"},
                                                                                   {"compl", "~"}}};
    const auto* const found = std::ranges::find(kNames, name, &std::pair<std::string_view, std::string_view>::first);
    return found == kNames.end() ? std::string_view{} : found->second;
}

PpToken truth(const PpToken& question, bool answer) noexcept {
    PpToken out = question;
    out.kind = PpKind::Number;
    out.text = answer ? "1" : "0";
    return out;
}

}  // namespace

bool ConditionEvaluator::holds(std::vector<PpToken> condition, std::string_view directive, SourceRange range) {
    problem_ = Problem::None;
    at_ = 0;
    depth_ = 0;
    const SourceRange place =
        condition.empty() ? range : SourceRange{condition.front().place.begin, condition.back().place.end};
    const std::size_t reported = diagnostics_.size();
    tokens_ = macros_.expand_all(answer(condition));
    tokens_.emplace_back();  // the end
    if (diagnostics_.size() > reported) {
        return false;
    }
    const Value value = problem_ == Problem::None ? conditional(true) : Value{};
    if (problem_ == Problem::None && next().kind != PpKind::End) {
        problem_ = Problem::Syntax;
    }
    switch (problem_) {
        case Problem::None: return value.bits != 0;
        case Problem::Syntax: diagnostics_.push_back(DiagnosticFactory::invalid_directive(range, directive)); break;
        case Problem::NoInteger: diagnostics_.push_back(DiagnosticFactory::not_constant(place)); break;
        case Problem::TooDeep:
            diagnostics_.push_back(DiagnosticFactory::nesting_too_deep(place, MacroExpander::kMaxNesting));
            break;
    }
    return false;
}

std::vector<PpToken> ConditionEvaluator::answer(const std::vector<PpToken>& condition) {
    std::vector<PpToken> out;
    for (std::size_t i = 0; i < condition.size(); ++i) {
        const PpToken& token = condition[i];
        const bool include = token.named("__has_include");
        const bool attribute = token.named("__has_cpp_attribute");
        if (!token.named("defined") && !include && !attribute) {
            out.push_back(token);
            continue;
        }
        const auto is = [&](std::size_t at, std::string_view symbol) {
            return at < condition.size() && condition[at].is(symbol);
        };
        const bool open = is(i + 1, "(");
        const std::size_t first = i + (open ? 2 : 1);
        // `defined NAME`, `defined(NAME)`, `__has_include(<name>)`, `__has_include("name")`...
        std::size_t last = first;
        if (include && is(first, "<")) {
            while (last < condition.size() && !condition[last].is(">")) {
                ++last;
            }
        } else if (attribute) {
            while (last + 1 < condition.size() && !condition[last + 1].is(")")) {
                ++last;
            }
        }
        const bool complete = last < condition.size() && (open ? is(last + 1, ")") : !include && !attribute);
        const bool valid = include ? is(first, "<") || (complete && condition[first].kind == PpKind::String)
                                   : complete && condition[first].kind == PpKind::Identifier;
        if (!complete || !valid) {
            fail(Problem::Syntax);
            return out;
        }
        bool found = false;
        if (include && condition[first].is("<")) {
            std::string name;
            for (std::size_t n = first + 1; n < last; ++n) {
                name.append(condition[n].text);
            }
            found = library::Headers::has(name, standard_);
        } else if (!include && !attribute) {
            const std::string_view name = condition[first].text;
            found = macros_.find(name) != nullptr || name == "__has_include" || name == "__has_cpp_attribute";
        }
        out.push_back(truth(token, found));
        i = open ? last + 1 : last;
    }
    return out;
}

// =============================================================================
// Calculating
// =============================================================================

ConditionEvaluator::Value ConditionEvaluator::fail(Problem problem) noexcept {
    if (problem_ == Problem::None) {
        problem_ = problem;
        at_ = tokens_.empty() ? 0 : tokens_.size() - 1;  // nothing more is read
    }
    return {};
}

const PpToken& ConditionEvaluator::next() const noexcept {
    return tokens_[at_];
}

std::string_view ConditionEvaluator::next_operator() const noexcept {
    const PpToken& token = next();
    if (token.kind == PpKind::Punctuator) {
        return token.text;
    }
    return token.kind == PpKind::Identifier ? symbol_of(token.text) : std::string_view{};
}

ConditionEvaluator::Value ConditionEvaluator::conditional(bool live) {
    const Value condition = binary(1, live);
    if (!next().is("?")) {
        return condition;
    }
    if (++depth_ > MacroExpander::kMaxNesting) {
        return fail(Problem::TooDeep);
    }
    ++at_;
    const Value yes = conditional(live && condition.bits != 0);
    if (!next().is(":")) {
        return fail(Problem::Syntax);
    }
    ++at_;
    const Value no = conditional(live && condition.bits == 0);
    --depth_;
    return {condition.bits != 0 ? yes.bits : no.bits, yes.is_unsigned || no.is_unsigned};
}

ConditionEvaluator::Value ConditionEvaluator::binary(int precedence, bool live) {
    Value left = unary(live);
    while (true) {
        const std::string_view op = next_operator();
        const int found = precedence_of(op);
        if (found < precedence || found == 0) {
            return left;
        }
        ++at_;
        const bool decided = (op == "&&" && left.bits == 0) || (op == "||" && left.bits != 0);
        const Value right = binary(found + 1, live && !decided);
        left = apply(op, left, right, live && !decided);
    }
}

ConditionEvaluator::Value ConditionEvaluator::unary(bool live) {
    const std::string_view op = next_operator();
    if (op != "!" && op != "~" && op != "-" && op != "+") {
        return primary(live);
    }
    if (++depth_ > MacroExpander::kMaxNesting) {
        return fail(Problem::TooDeep);
    }
    ++at_;
    const Value value = unary(live);
    --depth_;
    if (op == "!") {
        return {value.bits == 0 ? 1 : 0, false};
    }
    if (op == "~") {
        return {~value.bits, value.is_unsigned};
    }
    return op == "-" ? apply("-", {0, value.is_unsigned}, value, live) : value;
}

ConditionEvaluator::Value ConditionEvaluator::primary(bool live) {
    const PpToken& token = next();
    if (token.is("(")) {
        if (++depth_ > MacroExpander::kMaxNesting) {
            return fail(Problem::TooDeep);
        }
        ++at_;
        const Value value = conditional(live);
        if (!next().is(")")) {
            return fail(Problem::Syntax);
        }
        ++at_;
        --depth_;
        return value;
    }
    if (token.kind == PpKind::Identifier && symbol_of(token.text).empty()) {
        ++at_;
        return {token.text == "true" ? 1 : 0, false};
    }
    if (token.kind == PpKind::Character) {
        const auto text = EscapeDecoder::decode(token.text.substr(1, token.text.size() - 2));
        if (token.text.front() != '\'' || !text || text->size() != 1) {
            return fail(Problem::NoInteger);
        }
        ++at_;
        return {static_cast<signed char>(text->front()), false};
    }
    if (token.kind == PpKind::Number) {
        const auto value = IntegerLiteralParser::parse(token.text);
        if (!value) {
            return fail(Problem::NoInteger);
        }
        ++at_;
        const bool large = *value > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
        return {static_cast<std::int64_t>(*value), large || token.text.find_first_of("uU") != std::string_view::npos};
    }
    return fail(token.kind == PpKind::String ? Problem::NoInteger : Problem::Syntax);
}

ConditionEvaluator::Value ConditionEvaluator::apply(std::string_view op, Value a, Value b, bool live) {
    if (op == "&&") {
        return {a.bits != 0 && b.bits != 0 ? 1 : 0, false};
    }
    if (op == "||") {
        return {a.bits != 0 || b.bits != 0 ? 1 : 0, false};
    }
    if (!live) {
        return {0, a.is_unsigned || b.is_unsigned};
    }
    const auto ua = static_cast<std::uint64_t>(a.bits);
    const auto ub = static_cast<std::uint64_t>(b.bits);
    if (op == "<<" || op == ">>") {
        if (b.bits < 0 || b.bits > 63) {
            return fail(Problem::NoInteger);
        }
        if (op == "<<") {
            return {static_cast<std::int64_t>(ua << ub), a.is_unsigned};
        }
        return {a.is_unsigned ? static_cast<std::int64_t>(ua >> ub) : a.bits >> b.bits, a.is_unsigned};
    }
    const bool is_unsigned = a.is_unsigned || b.is_unsigned;
    if (op == "==" || op == "!=") {
        return {(a.bits == b.bits) == (op == "==") ? 1 : 0, false};
    }
    if (precedence_of(op) == precedence_of("<")) {
        const bool less = is_unsigned ? ua < ub : a.bits < b.bits;
        const bool greater = is_unsigned ? ua > ub : a.bits > b.bits;
        const bool holds = op == "<" ? less : op == ">" ? greater : op == "<=" ? !greater : !less;
        return {holds ? 1 : 0, false};
    }
    if (op == "&") {
        return {a.bits & b.bits, is_unsigned};
    }
    if (op == "|") {
        return {a.bits | b.bits, is_unsigned};
    }
    if (op == "^") {
        return {a.bits ^ b.bits, is_unsigned};
    }
    const bool divides = op == "/" || op == "%";
    if (divides && b.bits == 0) {
        return fail(Problem::NoInteger);
    }
    if (is_unsigned) {
        const std::uint64_t result = op == "+"   ? ua + ub
                                     : op == "-" ? ua - ub
                                     : op == "*" ? ua * ub
                                     : op == "/" ? ua / ub
                                                 : ua % ub;
        return {static_cast<std::int64_t>(result), true};
    }
    if (divides) {
        if (a.bits == std::numeric_limits<std::int64_t>::min() && b.bits == -1) {
            return fail(Problem::NoInteger);
        }
        return {op == "/" ? a.bits / b.bits : a.bits % b.bits, false};
    }
    std::int64_t result = 0;
    const bool fits = op == "+"   ? CheckedArithmetic::add(a.bits, b.bits, result)
                      : op == "-" ? CheckedArithmetic::sub(a.bits, b.bits, result)
                                  : CheckedArithmetic::mul(a.bits, b.bits, result);
    return fits ? Value{result, false} : fail(Problem::NoInteger);
}

}  // namespace cppi::parse
