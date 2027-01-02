/// @file ConditionalBinder.cpp
/// @brief Implementation of ConditionalBinder.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/ConditionalBinder.hpp"

#include "sema/ExpressionBinder.hpp"
#include "sema/InitializerBinder.hpp"
#include "sema/OverloadResolver.hpp"
#include "support/DiagnosticFactory.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace cppi::sema {

using detail::DiagnosticFactory;

ConditionalBinder::ConditionalBinder(AnalysisContext& ctx, SourceRange range, TypeRef type,
                                     std::function<BExprPtr()> object)
    : ctx_(ctx), range_(range), type_(type), object_(std::move(object)), then_(ctx.fn), else_(ctx.fn) {}

std::size_t ConditionalBinder::temporaries() const {
    return ctx_.fn != nullptr ? ctx_.fn->temporaries.size() : 0;
}

BExprPtr ConditionalBinder::bind(const ast::ConditionalExpr& c) {
    condition_ = ctx_.expressions->bind_condition(*c.condition);
    bind_side(*c.then_expr, then_);
    bind_side(*c.else_expr, else_);
    if (!condition_ || !then_.value || !else_.value) {
        return nullptr;
    }
    if (then_.creates || else_.creates) {
        return created_object();
    }
    if (auto object = named_object()) {
        return object;
    }
    if (!ctx_.types.is_record(then_.value->type) && !ctx_.types.is_record(else_.value->type)) {
        return scalar();
    }
    const auto common = common_class();
    if (!common) {
        return refuse();
    }
    create_at(ctx_.allocate_local(std::max<std::uint32_t>(1, ctx_.types.cells(*common))), *common);
    return created_object();
}

void ConditionalBinder::bind_side(const ast::Expr& written, Side& side) {
    const std::size_t mark = temporaries();
    side.value = object_ ? ctx_.expressions->bind_result(written, type_, object_, side.creates)
                         : ctx_.expressions->bind(written);
    if (side.value && !then_.creates && !side.creates && ctx_.types.is_record(side.value->type)) {
        if (const auto slot = ExpressionBinder::object_slot(*side.value)) {
            std::erase_if(ctx_.fn->temporaries, [&](const FunctionContext::Temporary& t) { return t.offset == *slot; });
            create_at(*slot, side.value->type);
            side.creates = true;
        }
    }
    side.part.claim(mark);
}

void ConditionalBinder::create_at(std::uint32_t offset, TypeRef type) {
    type_ = type;
    slot_ = offset;
    BVar object;
    object.offset = offset;
    object.cells = std::max<std::uint32_t>(1, ctx_.types.cells(type));
    object_ = [object, type, range = range_] { return ExpressionBinder::make(type, true, range, object); };
}

BExprPtr ConditionalBinder::named_object() {
    const TypeTable& types = ctx_.types;
    BExprPtr& a = then_.value;
    BExprPtr& b = else_.value;
    if (!a->lvalue || !b->lvalue || types.is_array(a->type)) {
        return nullptr;
    }
    if (types.is_record(a->type) && types.is_record(b->type)) {
        // `c ? dog : animal`, with a Dog that is an Animal: one of the two, as an Animal.
        a = ctx_.expressions->base_subobject(std::move(a), types.info(b->type).decl);
        b = ctx_.expressions->base_subobject(std::move(b), types.info(a->type).decl);
        if (a->expiring != b->expiring) {
            return nullptr;
        }
    }
    if (a->type != b->type) {
        return nullptr;
    }
    const bool is_const = a->is_const || b->is_const;
    const bool expiring = a->expiring && b->expiring;
    auto out = finish(a->type, true);
    out->is_const = is_const;
    out->expiring = expiring;
    return out;
}

std::optional<TypeRef> ConditionalBinder::common_class() const {
    const BExpr& a = *then_.value;
    const BExpr& b = *else_.value;
    if (a.type == b.type) {
        return a.type;
    }
    const bool to_a = ctx_.types.is_record(a.type) && ctx_.overloads->rank(b, a.type) != ConversionRank::None;
    const bool to_b = ctx_.types.is_record(b.type) && ctx_.overloads->rank(a, b.type) != ConversionRank::None;
    if (to_a == to_b) {
        return std::nullopt;
    }
    return to_a ? a.type : b.type;
}

bool ConditionalBinder::create(Side& side) {
    if (side.value->type != type_ && ctx_.overloads->rank(*side.value, type_) == ConversionRank::None) {
        refuse();
        return false;
    }
    const SourceRange range = side.value->range;
    const std::size_t mark = temporaries();
    BTemp object;
    object.cells = slot_ ? std::max<std::uint32_t>(1, ctx_.types.cells(type_)) : 1;
    object.offset = slot_ ? *slot_ : ctx_.allocate_local(1);
    if (!ctx_.initializers->initialize_from(object_(), type_, std::move(side.value), object.init_stmts)) {
        return false;
    }
    side.value = ExpressionBinder::make(type_, true, range, std::move(object));
    side.part.claim(mark);
    return true;
}

BExprPtr ConditionalBinder::created_object() {
    for (Side* const side : {&then_, &else_}) {
        if (!side->creates && !create(*side)) {
            return nullptr;
        }
    }
    auto out = finish(type_, true);
    out->expiring = true;
    in_place_ = !slot_;
    if (slot_ && ctx_.initializers->needs_destruction(type_)) {
        ctx_.fn->temporaries.push_back(FunctionContext::Temporary{*slot_, type_, {}});
    }
    return out;
}

BExprPtr ConditionalBinder::scalar() {
    const TypeTable& types = ctx_.types;
    BExprPtr& a = then_.value;
    BExprPtr& b = else_.value;
    a = ctx_.expressions->to_rvalue(std::move(a));
    b = ctx_.expressions->to_rvalue(std::move(b));
    TypeRef type = 0;
    const bool arithmetic = types.is_arithmetic(a->type) && types.is_arithmetic(b->type);
    if (a->type == b->type || (!arithmetic && ctx_.conversions.rank(*b, a->type) != ConversionRank::None)) {
        type = a->type;
    } else if (arithmetic) {
        type = ctx_.conversions.common_arithmetic(a->type, b->type);
    } else if (ctx_.conversions.rank(*a, b->type) != ConversionRank::None) {
        type = b->type;
    } else {
        return refuse();
    }
    a = ctx_.conversions.convert(std::move(a), type);
    b = ctx_.conversions.convert(std::move(b), type);
    return finish(type, false);
}

BExprPtr ConditionalBinder::finish(TypeRef type, bool lvalue) {
    condition_ = then_.part.pending(else_.part.pending(std::move(condition_)));
    return ExpressionBinder::make(type, lvalue, range_,
                                  BConditional{std::move(condition_), then_.part.entered(std::move(then_.value)),
                                               else_.part.entered(std::move(else_.value)), slot_});
}

BExprPtr ConditionalBinder::refuse() {
    const TypeTable& types = ctx_.types;
    ctx_.report(DiagnosticFactory::invalid_operands(range_, "?:", types.name(then_.value->type),
                                                    types.name(else_.value->type)));
    return nullptr;
}

}  // namespace cppi::sema
