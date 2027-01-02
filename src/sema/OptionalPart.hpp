#pragma once

/// @file OptionalPart.hpp
/// @brief The temporaries of a part of an expression that not every run gets to.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/BoundTree.hpp"
#include "sema/FunctionContext.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace cppi::sema {

/// The `b` of `a && b`, and each side of `c ? a : b`. A temporary made there exists only if the
/// program got to it, so a flag of the frame tells it, and the statement destroys it only then.
class OptionalPart {
public:
    /// A part of an expression of the function `fn` (null outside one: without temporaries).
    explicit OptionalPart(FunctionContext* fn) noexcept : fn_(fn) {}

    /// Every temporary after the first `mark` ones belongs to this part.
    void claim(std::size_t mark);
    /// `value`, that first notes that the program got here.
    [[nodiscard]] BExprPtr entered(BExprPtr value) const { return noting(true, std::move(value)); }
    /// `value`, that first notes that the program has not got to this part: what is evaluated before it.
    [[nodiscard]] BExprPtr pending(BExprPtr value) const { return noting(false, std::move(value)); }

private:
    /// `flag_ = entered, value`; only `value` if there are no temporaries.
    [[nodiscard]] BExprPtr noting(bool entered, BExprPtr value) const;

    /// The function being bound.
    FunctionContext* fn_;
    /// The frame cell of the flag, once there is a temporary that needs it.
    std::optional<std::uint32_t> flag_;
};

}  // namespace cppi::sema
