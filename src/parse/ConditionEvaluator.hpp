#pragma once

/// @file ConditionEvaluator.hpp
/// @brief Calculates the conditions of `#if` and `#elif`.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/MacroExpander.hpp"
#include "parse/PpToken.hpp"

#include <cppi/Diagnostic.hpp>
#include <cppi/Standard.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace cppi::parse {

/// Calculates the conditions of `#if` and `#elif` ([cpp.cond] in the
/// standard): integers of 64 bits, where a name that is not a macro is 0.
class ConditionEvaluator {
public:
    /// @param macros The macros defined at the directive.
    /// @param diagnostics Where mistakes are reported.
    /// @param standard The standard of the program: `__has_include` depends on it.
    ConditionEvaluator(MacroExpander& macros, std::vector<Diagnostic>& diagnostics, Standard standard) noexcept
        : macros_(macros), diagnostics_(diagnostics), standard_(standard) {}

    /// True if the condition holds. One that is wrong is reported and does not hold.
    /// @param condition Its tokens.
    /// @param directive The name of the directive.
    /// @param range The place of the directive.
    [[nodiscard]] bool holds(std::vector<PpToken> condition, std::string_view directive, SourceRange range);

private:
    /// An integer; those without sign take in the others, as in C++.
    struct Value {
        std::int64_t bits = 0;
        bool is_unsigned = false;
    };
    /// Why a condition cannot be calculated.
    enum class Problem : std::uint8_t {
        None,       ///< it can
        Syntax,     ///< it is not written correctly
        NoInteger,  ///< a part of it has no integer value, as a division by zero
        TooDeep,    ///< it is nested too deep
    };

    /// Replaces `defined`, `__has_include` and `__has_cpp_attribute` with 1 or 0.
    [[nodiscard]] std::vector<PpToken> answer(const std::vector<PpToken>& condition);
    /// Calculates from the next token on. What is not `live` does not decide
    /// the condition: a division by zero there is not a mistake.
    Value conditional(bool live);
    /// Operators that bind at least as tightly as `precedence`.
    Value binary(int precedence, bool live);
    /// A value with the operators before it.
    Value unary(bool live);
    /// A number, a name or something in parentheses.
    Value primary(bool live);
    /// The result of an operator.
    Value apply(std::string_view op, Value a, Value b, bool live);

    /// Notes the first problem.
    Value fail(Problem problem) noexcept;
    /// The next token (PpKind::End: there are no more).
    [[nodiscard]] const PpToken& next() const noexcept;
    /// The operator that the next token is, with `and`, `or`... as symbols ("" if it is none).
    [[nodiscard]] std::string_view next_operator() const noexcept;

    /// The macros.
    MacroExpander& macros_;
    /// Where mistakes are reported.
    std::vector<Diagnostic>& diagnostics_;
    /// The standard of the program.
    Standard standard_;
    /// The condition, with its macros replaced.
    std::vector<PpToken> tokens_;
    /// The next token.
    std::size_t at_ = 0;
    /// Parentheses, operators and `?:` being read.
    std::uint32_t depth_ = 0;
    /// The first problem found.
    Problem problem_ = Problem::None;
};

}  // namespace cppi::parse
