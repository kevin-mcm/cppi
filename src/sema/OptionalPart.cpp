/// @file OptionalPart.cpp
/// @brief Implementation of OptionalPart.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/OptionalPart.hpp"

#include "sema/ExpressionBinder.hpp"

#include <utility>

namespace cppi::sema {

void OptionalPart::claim(std::size_t mark) {
    if (fn_ == nullptr) {
        return;
    }
    for (std::size_t i = mark; i < fn_->temporaries.size(); ++i) {
        if (!flag_) {
            flag_ = fn_->frame.allocate(1);
        }
        fn_->temporaries[i].flags.push_back(*flag_);
    }
}

BExprPtr OptionalPart::noting(bool entered, BExprPtr value) const {
    if (!flag_ || !value) {
        return value;
    }
    const SourceRange range = value->range;
    BVar flag;
    flag.offset = *flag_;
    BAssign note;
    note.target = ExpressionBinder::make(TypeTable::kBool, true, range, flag);
    note.value = ExpressionBinder::constant(TypeTable::kBool, entered ? 1 : 0, range);
    const TypeRef type = value->type;
    const bool lvalue = value->lvalue;
    const bool is_const = value->is_const;
    const bool expiring = value->expiring;
    auto out = ExpressionBinder::make(
        type, lvalue, range,
        BComma{ExpressionBinder::make(TypeTable::kBool, true, range, std::move(note)), std::move(value)});
    out->is_const = is_const;
    out->expiring = expiring;
    return out;
}

}  // namespace cppi::sema
