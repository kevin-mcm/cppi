/// @file ExpressionBinder.cpp
/// @brief Implementation of ExpressionBinder.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/ExpressionBinder.hpp"
#include "library/LibraryParts.hpp"
#include "library/LibraryStandards.hpp"

#include "sema/CaptureAnalysis.hpp"
#include "sema/ConditionalBinder.hpp"
#include "sema/DeclarationBinder.hpp"
#include "sema/InitializerBinder.hpp"
#include "sema/Intrinsics.hpp"
#include "sema/LvalueCloner.hpp"
#include "sema/Nesting.hpp"
#include "sema/OperatorText.hpp"
#include "sema/OptionalPart.hpp"
#include "sema/OverloadResolver.hpp"
#include "sema/PendingBodies.hpp"
#include "sema/StatementBinder.hpp"
#include "sema/TemplateEngine.hpp"
#include "sema/TypeResolver.hpp"
#include "support/CheckedArithmetic.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/NameSuggester.hpp"
#include "support/Overloaded.hpp"
#include "support/Trial.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <set>
#include <utility>
#include <variant>

namespace cppi::sema {

using detail::DiagnosticFactory;
using detail::NameSuggester;

namespace {

/// The temporary of the frame at `offset` is complete.
BStmt ready(std::uint32_t offset, SourceRange range) {
    BStmt done;
    done.range = range;
    done.node = BReady{offset};
    return done;
}

BinOp to_binop(ast::BinaryOp op) {
    using ast::BinaryOp;
    switch (op) {
        case BinaryOp::Add: return BinOp::Add;
        case BinaryOp::Sub: return BinOp::Sub;
        case BinaryOp::Mul: return BinOp::Mul;
        case BinaryOp::Div: return BinOp::Div;
        case BinaryOp::Mod: return BinOp::Mod;
        case BinaryOp::Shl: return BinOp::Shl;
        case BinaryOp::Shr: return BinOp::Shr;
        case BinaryOp::BitAnd: return BinOp::BitAnd;
        case BinaryOp::BitOr: return BinOp::BitOr;
        case BinaryOp::BitXor: return BinOp::BitXor;
        case BinaryOp::Eq: return BinOp::Eq;
        case BinaryOp::Ne: return BinOp::Ne;
        case BinaryOp::Lt: return BinOp::Lt;
        case BinaryOp::Gt: return BinOp::Gt;
        case BinaryOp::Le: return BinOp::Le;
        case BinaryOp::Ge: return BinOp::Ge;
        default: return BinOp::Add;
    }
}

bool is_comparison(ast::BinaryOp op) {
    using ast::BinaryOp;
    return op == BinaryOp::Eq || op == BinaryOp::Ne || op == BinaryOp::Lt || op == BinaryOp::Gt || op == BinaryOp::Le ||
           op == BinaryOp::Ge;
}

}  // namespace

// =============================================================================
// Entry points
// =============================================================================

BExprPtr ExpressionBinder::bind(const ast::Expr& expr, Use use) {
    const Nesting nesting(ctx_);
    if (ctx_.gave_up()) {
        return nullptr;
    }
    return bind_node(expr, use);
}

BExprPtr ExpressionBinder::bind_rvalue(const ast::Expr& expr) {
    auto e = bind(expr);
    return e ? to_rvalue(std::move(e)) : nullptr;
}

BExprPtr ExpressionBinder::bind_converted(const ast::Expr& expr, TypeRef to) {
    auto e = bind_rvalue(expr);
    return e ? convert_to(std::move(e), to) : nullptr;
}

BExprPtr ExpressionBinder::bind_condition(const ast::Expr& expr) {
    if (std::holds_alternative<ast::AssignExpr>(expr.node) && !std::get<ast::AssignExpr>(expr.node).op.has_value()) {
        ctx_.report(DiagnosticFactory::assignment_in_condition(expr.range));
    }
    auto e = bind_rvalue(expr);
    return e ? to_condition(std::move(e)) : nullptr;
}

BExprPtr ExpressionBinder::to_rvalue(BExprPtr expr) {
    if (expr && expr->braced != nullptr) {
        // A braced list only initializes something (a parameter, `v = {...}`), never as a value.
        ctx_.report(DiagnosticFactory::unsupported_syntax(expr->range, "braced list here"));
        return nullptr;
    }
    if (!expr || !expr->lvalue) {
        return expr;
    }
    const TypeTable& types = ctx_.types;
    if (types.is_array(expr->type)) {
        const TypeRef element = types.info(expr->type).target;
        const TypeRef pointer = ctx_.types.pointer_to(element, expr->is_const);
        const SourceRange range = expr->range;
        BConvert decay;
        decay.conv = Conv::ArrayDecay;
        decay.cells = ctx_.types.cells(element);
        decay.operand = std::move(expr);
        return make(pointer, false, range, std::move(decay));
    }
    if (types.is_record(expr->type)) {
        return expr;  // records are handled through their address
    }
    const TypeRef type = expr->type;
    const SourceRange range = expr->range;
    return make(type, false, range, BLoad{std::move(expr)});
}

BExprPtr ExpressionBinder::convert_to(BExprPtr rvalue, TypeRef to) {
    if (!rvalue) {
        return nullptr;
    }
    if (rvalue->type == to) {
        return rvalue;
    }
    if (ctx_.types.is_record(rvalue->type) && !ctx_.types.is_record(to)) {
        if (auto op = ctx_.overloads->conversion_operator(rvalue->type, to, false)) {
            return convert_to(to_rvalue(call_conversion(std::move(rvalue), *op)), to);
        }
    }
    if (ctx_.types.is_record(rvalue->type) || ctx_.types.is_record(to) ||
        ctx_.conversions.rank(*rvalue, to) == ConversionRank::None) {
        ctx_.report(
            DiagnosticFactory::cannot_convert(rvalue->range, ctx_.types.name(rvalue->type), ctx_.types.name(to)));
        return nullptr;
    }
    return ctx_.conversions.convert(std::move(rvalue), to);
}

BExprPtr ExpressionBinder::to_number(BExprPtr expr) {
    if (!expr || !ctx_.types.is_record(expr->type)) {
        return expr;
    }
    for (const TypeRef target : {TypeTable::kDouble, TypeTable::kLong, TypeTable::kInt, TypeTable::kBool}) {
        if (auto op = ctx_.overloads->conversion_operator(expr->type, target, false)) {
            return call_conversion(std::move(expr), *op);
        }
    }
    return expr;
}

BExprPtr ExpressionBinder::call_conversion(BExprPtr object, std::uint32_t function) {
    const SourceRange range = object->range;
    return call_method(std::move(object), ctx_.functions[function].name, {}, range);
}

BExprPtr ExpressionBinder::to_condition(BExprPtr expr) {
    if (!expr) {
        return nullptr;
    }
    const TypeTable& types = ctx_.types;
    if (types.is_record(expr->type)) {
        // `if (ptr)` on a class: its (possibly explicit) operator bool.
        if (auto op = ctx_.overloads->conversion_operator(expr->type, TypeTable::kBool, true)) {
            auto converted = to_rvalue(call_conversion(std::move(expr), *op));
            return converted ? to_condition(std::move(converted)) : nullptr;
        }
    }
    if (types.is_arithmetic(expr->type) || types.is_pointer(expr->type)) {
        return ctx_.conversions.convert(std::move(expr), TypeTable::kBool);
    }
    ctx_.report(DiagnosticFactory::cannot_convert(expr->range, types.name(expr->type), "bool"));
    return nullptr;
}

BExprPtr ExpressionBinder::convert_object(BExprPtr object, TypeRef to) {
    const TypeTable& types = ctx_.types;
    if (!object || object->type == to || !types.is_record(object->type) ||
        (types.is_record(to) &&
         (ctx_.hierarchy.find_base(types.info(object->type).decl, types.info(to).decl).has_value() ||
          ctx_.overloads->converts_by_constructor(*object, to)))) {
        return object;
    }
    const auto operation = ctx_.overloads->conversion_operator(object->type, to, false);
    return operation ? call_conversion(std::move(object), *operation) : std::move(object);
}

BExprPtr ExpressionBinder::as_argument(BExprPtr arg, TypeRef param) {
    TypeTable& types = ctx_.types;
    if (types.is_reference(param) ? types.is_record(types.info(param).target) ||
                                        ctx_.overloads->reference_operator(arg->type, param).has_value()
                                  : types.is_record(param)) {
        arg = convert_object(std::move(arg), types.is_reference(param) ? types.info(param).target : param);
        if (!arg) {
            return nullptr;
        }
    }
    if (types.is_rvalue_reference(param)) {
        const TypeInfo ref = types.info(param);
        if (arg->lvalue && arg->type != ref.target && types.is_record(arg->type) && types.is_record(ref.target)) {
            arg = base_subobject(std::move(arg), types.info(ref.target).decl);
        }
        if (!arg->lvalue || arg->type != ref.target) {
            if (types.is_record(ref.target)) {
                const SourceRange at = arg->range;
                std::vector<BExprPtr> one;
                one.push_back(std::move(arg));
                arg = construct_temporary(ref.target, std::move(one), at);
            } else {
                auto value = convert_to(to_rvalue(std::move(arg)), ref.target);
                arg = value ? materialize(std::move(value)) : nullptr;
            }
            if (!arg) {
                return nullptr;
            }
            arg->is_const = false;
        }
        const SourceRange range = arg->range;
        return make(types.pointer_to(ref.target), false, range, BAddressOf{std::move(arg)});
    }
    if (types.is_reference(param)) {
        const TypeInfo ref = types.info(param);
        const bool same = arg->type == ref.target;
        if (arg->lvalue && types.is_record(arg->type) && !same) {
            arg = base_subobject(std::move(arg), types.info(ref.target).decl);
        }
        if (arg->lvalue && arg->type == ref.target && (ref.target_const || (!arg->is_const && !arg->expiring))) {
            const SourceRange range = arg->range;
            return make(types.pointer_to(ref.target, ref.target_const), false, range, BAddressOf{std::move(arg)});
        }
        if (!ref.target_const) {  // through a pointer to a function: nothing ranked the arguments
            ctx_.report(DiagnosticFactory::reference_needs_lvalue(arg->range, types.name(param)));
            return nullptr;
        }
        if (types.is_record(ref.target)) {
            // A temporary built by a converting constructor (or a record temporary).
            const SourceRange range = arg->range;
            BExprPtr temp = arg->type == ref.target ? std::move(arg) : [&] {
                std::vector<BExprPtr> one;
                one.push_back(std::move(arg));
                return construct_temporary(ref.target, std::move(one), range);
            }();
            if (!temp) {
                return nullptr;
            }
            return make(types.pointer_to(ref.target, true), false, range, BAddressOf{std::move(temp)});
        }
        // const T& bound to a value: the value lives in a temporary.
        auto value = convert_to(to_rvalue(std::move(arg)), ref.target);
        if (!value) {
            return nullptr;
        }
        auto temp = materialize(std::move(value));
        const SourceRange range = temp->range;
        return make(types.pointer_to(ref.target, true), false, range, BAddressOf{std::move(temp)});
    }
    if (types.is_record(param)) {
        // Pass by value: the callee works on a copy made here. A temporary
        // of the right type already is such a copy.
        const bool is_temporary = arg->type == param && (std::holds_alternative<BTemp>(arg->node) || object_slot(*arg));
        if (!is_temporary) {
            const SourceRange range = arg->range;
            std::vector<BExprPtr> one;
            one.push_back(std::move(arg));
            arg = construct_temporary(param, std::move(one), range);
            if (!arg) {
                return nullptr;
            }
        }
        const SourceRange range = arg->range;
        return make(types.pointer_to(param), false, range, BAddressOf{std::move(arg)});
    }
    return convert_to(to_rvalue(std::move(arg)), param);
}

BExprPtr ExpressionBinder::referred(BExprPtr pointer) const {
    const TypeInfo info = ctx_.types.info(pointer->type);
    const SourceRange range = pointer->range;
    const TypeRef type = pointer->type;
    BDeref deref;
    deref.cells = ctx_.types.cells(info.target);
    deref.pointer = make(type, false, range, BLoad{std::move(pointer)});
    auto object = make(info.target, true, range, std::move(deref));
    object->is_const = info.target_const;
    return object;
}

BExprPtr ExpressionBinder::materialize(BExprPtr value) {
    const TypeRef type = value->type;
    const SourceRange range = value->range;
    BTemp temp;
    temp.offset = ctx_.allocate_local(1);
    temp.cells = 1;
    temp.init = std::move(value);
    auto e = make(type, true, range, std::move(temp));
    e->is_const = true;
    e->expiring = true;
    return e;
}

Symbol* ExpressionBinder::static_member(std::uint32_t record, std::string_view name) const {
    const RecordInfo& info = ctx_.types.record_at(record);
    if (info.statics != nullptr) {
        if (Symbol* s = info.statics->find(name);
            s != nullptr && (s->kind == SymbolKind::Variable || s->kind == SymbolKind::Constant)) {
            return s;
        }
    }
    for (const BaseInfo& base : info.bases) {
        if (Symbol* s = static_member(base.record, name)) {
            return s;
        }
    }
    return nullptr;
}

Symbol* ExpressionBinder::find(const std::string& name) const {
    Symbol* const symbol = ctx_.symbols.lookup(name);
    return symbol == nullptr && library::LibraryParts::is_of_c(name) ? ctx_.symbols.lookup_qualified({"std"}, name)
                                                                     : symbol;
}

BExprPtr ExpressionBinder::static_value(const Symbol& member, const std::string& name, SourceRange range) const {
    return member.kind == SymbolKind::Constant ? constant(member.type, member.value, range)
                                               : variable(member, name, range);
}

BExprPtr ExpressionBinder::variable(const Symbol& symbol, const std::string& name, SourceRange range) const {
    if (symbol.member_of) {  // a static data member: its class decides who may use it
        const auto access = static_cast<ast::Access>(symbol.member_access);
        if (!may_use(access, *symbol.member_of)) {
            ctx_.report(
                DiagnosticFactory::inaccessible_member(range, name, ctx_.types.record_at(*symbol.member_of).name,
                                                       access == ast::Access::Private ? "private" : "protected"));
            return nullptr;
        }
    }
    BVar v;
    v.offset = symbol.offset;
    v.global = symbol.global;
    v.reference = symbol.reference;
    v.rvalue_reference = symbol.rvalue_reference;
    v.copied = symbol.copied;
    v.cells = ctx_.types.cells(symbol.type);
    v.constant = symbol.constant;
    v.name = name;
    auto e = make(symbol.type, true, range, std::move(v));
    e->is_const = symbol.is_const;
    return e;
}

BExprPtr ExpressionBinder::this_pointer(SourceRange range) {
    if (ctx_.fn == nullptr || !ctx_.fn->record || !ctx_.fn->has_this) {
        ctx_.report(DiagnosticFactory::declaration_not_allowed(range, "this"));
        return nullptr;
    }
    const TypeRef record = ctx_.types.record_type(*ctx_.fn->record);
    const TypeRef pointer = ctx_.types.pointer_to(record, ctx_.fn->const_this);
    if (ctx_.fn->object != nullptr) {
        return make(pointer, false, range, BAddressOf{this_object(range)});
    }
    BVar self;
    self.offset = 0;
    self.cells = 1;
    auto var = make(pointer, true, range, std::move(self));
    return make(pointer, false, range, BLoad{std::move(var)});
}

BExprPtr ExpressionBinder::function_pointer(std::uint32_t function, SourceRange range) {
    TypeTable& types = ctx_.types;
    ctx_.bodies->deduce(function, range);
    ctx_.bodies->use(function, range);
    const FunctionInfo& fn = ctx_.functions[function];
    std::vector<TypeRef> params;
    params.reserve(fn.params.size());
    for (const ParamInfo& p : fn.params) {
        params.push_back(p.type);
    }
    const TypeRef type = types.pointer_to(types.function_type(fn.return_type, params));
    ctx_.called.insert(function);  // it may be called: an undefined one is an error
    return constant(type, static_cast<std::int64_t>(function) + 1, range);
}

BExprPtr ExpressionBinder::indirect_call(BExprPtr target, std::vector<BExprPtr> args, SourceRange range) {
    const TypeTable& types = ctx_.types;
    if (!target) {
        return nullptr;
    }
    const auto signature = types.signature(types.info(target->type).target);  // copy: binding may add types
    const auto& [result, params] = signature;
    if (args.size() != params.size()) {
        ctx_.report(
            DiagnosticFactory::no_matching_function(range, types.name(target->type), ctx_.overloads->describe(args)));
        return nullptr;
    }
    BCall call;
    for (std::size_t i = 0; i < args.size(); ++i) {
        auto argument = as_argument(std::move(args[i]), params[i]);
        if (!argument) {
            return nullptr;
        }
        call.args.push_back(std::move(argument));
    }
    call.indirect = std::move(target);
    return returned(std::move(call), result, range);
}

BExprPtr ExpressionBinder::returned(BCall call, TypeRef type, SourceRange range) {
    TypeTable& types = ctx_.types;
    if (types.is_reference(type)) {
        const TypeInfo ref = types.info(type);
        auto pointer = make(types.pointer_to(ref.target, ref.target_const), false, range, std::move(call));
        BDeref deref;
        deref.cells = types.cells(ref.target);
        deref.pointer = std::move(pointer);
        auto e = make(ref.target, true, range, std::move(deref));
        e->is_const = ref.target_const;
        e->expiring = ref.count == 1;  // a function returning T&& yields an expiring object
        return e;
    }
    if (types.is_record(type)) {
        call.result_temp = ctx_.allocate_local(types.cells(type));
        if (ctx_.initializers->needs_destruction(type)) {
            ctx_.fn->temporaries.push_back(FunctionContext::Temporary{*call.result_temp, type, {}});
        }
        auto e = make(type, true, range, std::move(call));
        e->expiring = true;
        return e;
    }
    return make(type, false, range, std::move(call));
}

BExprPtr ExpressionBinder::tuple_get(const ast::CallExpr& c, std::vector<BExprPtr>& args, SourceRange range) {
    // `std::get<I>(t)` on a std::tuple or std::pair: element I, whose type depends
    // on I (the prelude cannot say that without partial specialization).
    const TypeTable& types = ctx_.types;
    const bool std_scope = c.scope.empty() || (c.scope.size() == 1 && c.scope.front() == "std");
    if (c.callee != "get" || !std_scope || c.template_args.size() != 1 || args.size() != 1 ||
        !types.is_record(args.front()->type) || ctx_.templates == nullptr) {
        return nullptr;
    }
    const auto origin = ctx_.templates->origin(args.front()->type);
    const bool tuple = origin && ctx_.templates->is_library_template(origin->first, "tuple");
    const bool pair = origin && ctx_.templates->is_library_template(origin->first, "pair");
    if (!tuple && !pair) {
        return nullptr;
    }
    const ast::TypeDesc& desc = c.template_args.front();
    std::optional<std::int64_t> index;
    if (desc.value) {
        if (auto bound = bind(*desc.value)) {
            index = ctx_.constants.integer(*bound);
        }
    } else if (const Symbol* s = ctx_.symbols.lookup(desc.spec.name); s != nullptr) {
        index = s->kind == SymbolKind::Constant ? std::optional(s->value) : s->constant;
    }
    const auto& fields = types.record(args.front()->type).fields;
    const auto count = static_cast<std::int64_t>(std::count_if(fields.begin(), fields.end(), [&](const FieldInfo& f) {
        return !(types.is_record(f.type) && types.record(f.type).name == "__tuple_none");
    }));
    if (!index || *index < 0 || *index >= count) {
        ctx_.report(DiagnosticFactory::not_constant(desc.spec.range));
        return nullptr;
    }
    std::string name = "__" + std::to_string(*index);
    if (pair) {
        name = *index == 0 ? "first" : "second";
    }
    return member_of(std::move(args.front()), name, range, range, false);
}

bool ExpressionBinder::names_member(const std::string& name) const {
    if (ctx_.fn == nullptr || !ctx_.fn->record || ctx_.symbols.lookup_local(name) != nullptr) {
        return false;
    }
    const TypeTable& types = ctx_.types;
    const auto has = [&](std::uint32_t record) { return members_.find(record, name).kind != MemberResult::Kind::None; };
    const auto& fields = types.record_at(*ctx_.fn->record).fields;
    return has(*ctx_.fn->record) || std::ranges::any_of(fields, [&](const FieldInfo& f) {
               // A lambda that captured `this`: see captured_this().
               return (f.name == "__this" && has(types.info(types.info(f.type).target).decl)) ||
                      (f.name == "__self" && has(types.info(f.type).decl));
           });
}

BExprPtr ExpressionBinder::captured_this(SourceRange range) {
    // Inside a lambda's operator(): the closure's __this (the object it captured
    // with [this]), or the address of its __self (the copy made by [*this]).
    if (ctx_.fn == nullptr || !ctx_.fn->record || !ctx_.fn->has_this) {
        return nullptr;
    }
    const TypeTable& types = ctx_.types;
    for (const FieldInfo& f : types.record_at(*ctx_.fn->record).fields) {
        if (f.name != "__this" && f.name != "__self") {
            continue;
        }
        auto closure = this_object(range);
        if (!closure) {
            return nullptr;
        }
        auto field = member_of(std::move(closure), f.name, range, range, false);
        if (!field) {
            return nullptr;
        }
        if (f.name == "__this") {
            return to_rvalue(std::move(field));
        }
        const TypeRef pointer = ctx_.types.pointer_to(field->type, field->is_const);
        return make(pointer, false, range, BAddressOf{std::move(field)});
    }
    return nullptr;
}

BExprPtr ExpressionBinder::this_object(SourceRange range) {
    if (ctx_.fn != nullptr && ctx_.fn->object != nullptr) {
        auto object = LvalueCloner::clone(*ctx_.fn->object);
        object->range = range;
        object->is_const = false;
        return object;
    }
    auto self = this_pointer(range);
    if (!self) {
        return nullptr;
    }
    const TypeInfo& info = ctx_.types.info(self->type);
    BDeref deref;
    deref.cells = ctx_.types.cells(info.target);
    deref.pointer = std::move(self);
    auto e = make(info.target, true, range, std::move(deref));
    e->is_const = info.target_const;
    return e;
}

BExprPtr ExpressionBinder::base_subobject(BExprPtr object, std::uint32_t base_record) {
    TypeTable& types = ctx_.types;
    if (!types.is_record(object->type) || types.info(object->type).decl == base_record) {
        return object;
    }
    auto path = ctx_.hierarchy.find_base(types.info(object->type).decl, base_record);
    if (!path) {
        return object;
    }
    const TypeRef base_type = types.record_type(base_record);
    const SourceRange range = object->range;
    const bool is_const = object->is_const;
    if (path->via_virtual) {
        const TypeRef pointer = types.pointer_to(object->type, is_const);
        auto address = make(pointer, false, range, BAddressOf{std::move(object)});
        auto adjusted = ctx_.conversions.convert(std::move(address), types.pointer_to(base_type, is_const));
        BDeref deref;
        deref.cells = types.cells(base_type);
        deref.pointer = std::move(adjusted);
        auto e = make(base_type, true, range, std::move(deref));
        e->is_const = is_const;
        return e;
    }
    BMember m;
    m.base = std::move(object);
    m.offset = path->offset;
    m.cells = types.record_at(base_record).nv_size;
    m.is_base = true;
    auto e = make(base_type, true, range, std::move(m));
    e->is_const = is_const;
    return e;
}

BExprPtr ExpressionBinder::make_call(const Callee& callee, std::vector<BExprPtr> args, SourceRange range,
                                     std::optional<std::uint32_t> virtual_slot) {
    const TypeTable& types = ctx_.types;
    if (callee.intrinsic) {
        const TypeRef result = ctx_.overloads->return_type(callee);
        return make(result, false, range, BIntrinsic{static_cast<std::uint8_t>(callee.id), std::move(args)});
    }
    if (callee.host) {
        const TypeRef result = ctx_.overloads->return_type(callee);
        return make(result, false, range, BHostCall{FunctionId{callee.id}, std::move(args)});
    }
    ctx_.bodies->deduce(callee.id, range);
    const FunctionInfo& info = ctx_.functions[callee.id];
    if (info.attributes.deprecated && ctx_.library_depth == 0) {
        ctx_.report(DiagnosticFactory::deprecated_function(range, info.display, info.attributes.reason));
    }
    if (info.return_unknown) {
        return nullptr;
    }
    if (ctx_.unevaluated == 0) {
        ctx_.bodies->use(callee.id, range);
    }
    if (!ctx_.sink.muted() && ctx_.unevaluated == 0) {  // a trial calls nothing
        ctx_.called.insert(callee.id);
    }
    BCall call;
    call.function = callee.id;
    call.args = std::move(args);
    call.virtual_slot = virtual_slot;
    const TypeRef ret = info.return_type;
    auto result = returned(std::move(call), ret, range);
    // C++20 consteval: the call is evaluated now (except inside another
    // consteval function, which is itself evaluated where it is called).
    const bool immediate = ctx_.functions[callee.id].is_consteval && ctx_.unevaluated == 0 &&
                           (ctx_.fn == nullptr || !ctx_.functions[ctx_.fn->function].is_consteval);
    if (immediate && types.is_scalar(ret)) {
        const auto value = ctx_.constants.eval(*result);
        if (!value) {
            ctx_.report(DiagnosticFactory::not_constant(range));
            return nullptr;
        }
        return constant(ret, *value, range);
    }
    return result;
}

// =============================================================================
// Dispatch
// =============================================================================

BExprPtr ExpressionBinder::bind_node(const ast::Expr& e, Use use) {
    const SourceRange range = e.range;
    const ast::Expr* const outer = std::exchange(current_, &e);
    auto bound = std::visit(detail::Overloaded{
                                [&](const ast::CallExpr& c) { return call(c, range); },
                                [&](const ast::UnaryExpr& u) { return unary(u, range); },
                                [&](const ast::BinaryExpr& b) { return binary(b, range); },
                                [&](const ast::AssignExpr& a) { return assign(a, range); },
                                [&](const ast::IncDecExpr& i) { return inc_dec(i, range); },
                                [&](const ast::ConditionalExpr& c) { return conditional(c, range); },
                                [&](const ast::SubscriptExpr& s) { return subscript(s, range); },
                                [&](const ast::MemberExpr& m) { return member(m, range); },
                                [&](const ast::CastExpr& c) { return cast(c, range); },
                                [&](const ast::NewExpr& n) { return new_expr(n, range); },
                                [&](const ast::DeleteExpr& d) { return delete_expr(d, range); },
                                [&](const ast::LambdaExpr& l) { return lambda(l, range); },
                                [&](const ast::RequiresExpr& r) { return requires_expr(r, range); },
                                [&](const auto&) { return bind_leaf(e, use); },
                            },
                            e.node);
    current_ = outer;
    return bound;
}

BExprPtr ExpressionBinder::bind_leaf(const ast::Expr& e, Use use) {
    const SourceRange range = e.range;
    return std::visit(
        detail::Overloaded{
            [&](const ast::IntLiteral& lit) { return int_literal(lit, range); },
            [&](const ast::FloatLiteral& lit) {
                return constant(TypeTable::kDouble, std::bit_cast<std::int64_t>(lit.value), range);
            },
            [&](const ast::BoolLiteral& lit) { return constant(TypeTable::kBool, lit.value ? 1 : 0, range); },
            [&](const ast::CharLiteral& lit) { return constant(TypeTable::kChar, lit.value, range); },
            [&](const ast::StringLiteral& lit) -> BExprPtr {
                if (ctx_.templates != nullptr) {
                    return ctx_.templates->string_literal(lit, range);
                }
                ctx_.report(DiagnosticFactory::feature_not_implemented(range, Feature::Strings));
                return nullptr;
            },
            [&](const ast::NullptrLiteral&) { return constant(TypeTable::kNullptr, 0, range); },
            [&](const ast::Identifier& id) { return identifier(id, range, use); },
            [&](const ast::SizeofExpr& s) { return size_of(s, range); },
            [&](const ast::InitList& l) -> BExprPtr {
                // Typed by where it goes (an argument, `v = {...}`): see BExpr::braced.
                auto list = make(TypeTable::kVoid, false, range, BConst{});
                list->braced = &l;
                return list;
            },
            [&](const ast::PackExpansion&) -> BExprPtr {  // outside a template, or not of its packs
                ctx_.report(DiagnosticFactory::nothing_to_expand(range));
                return nullptr;
            },
            [&](const ast::FoldExpr&) -> BExprPtr {
                ctx_.report(DiagnosticFactory::nothing_to_expand(range));
                return nullptr;
            },
            [&](const ast::ThisExpr&) {
                auto outer = captured_this(range);  // inside a lambda that captured `this`
                return outer ? std::move(outer) : this_pointer(range);
            },
            [&](const ast::Unsupported& u) -> BExprPtr {
                ctx_.features.explain(u, range);
                return nullptr;
            },
            [](const auto&) -> BExprPtr { return nullptr; },  // the ones with operands: see bind_node()
        },
        e.node);
}

// =============================================================================
// Literals and names
// =============================================================================

BExprPtr ExpressionBinder::int_literal(const ast::IntLiteral& lit, SourceRange range) {
    if (lit.out_of_range) {
        ctx_.report(DiagnosticFactory::integer_out_of_range(range, lit.text));
        return nullptr;
    }
    // The first type that can hold the value, as [lex.icon] lists them.
    const auto value = static_cast<std::uint64_t>(lit.value);
    const bool fits_int = value <= 0x7FFFFFFFU;
    const bool fits_uint = value <= 0xFFFFFFFFU;
    const bool fits_long = value <= 0x7FFFFFFFFFFFFFFFU;
    const bool may_be_unsigned = lit.is_unsigned || !lit.is_decimal;
    TypeRef type = TypeTable::kError;
    if (lit.is_unsigned) {
        type = (fits_uint && !lit.is_long) ? TypeTable::kUInt : TypeTable::kULong;
    } else if (!lit.is_long && fits_int) {
        type = TypeTable::kInt;
    } else if (!lit.is_long && fits_uint && may_be_unsigned) {
        type = TypeTable::kUInt;
    } else if (fits_long) {
        type = TypeTable::kLong;
    } else if (may_be_unsigned) {
        type = TypeTable::kULong;
    } else {
        ctx_.report(DiagnosticFactory::integer_out_of_range(range, lit.text));
        return nullptr;
    }
    return constant(type, lit.value, range);
}

std::vector<std::string> ExpressionBinder::value_names() const {
    auto names = ctx_.symbols.visible_names(
        [](const Symbol& s) { return s.kind == SymbolKind::Variable || s.kind == SymbolKind::Constant; });
    if (ctx_.fn != nullptr && ctx_.fn->record) {
        auto more = members_.names(*ctx_.fn->record);
        names.insert(names.end(), more.begin(), more.end());
    }
    return names;
}

BExprPtr ExpressionBinder::identifier(const ast::Identifier& id, SourceRange range, Use use) {
    TypeTable& types = ctx_.types;
    if (!id.scope.empty()) {
        if (Symbol* qualified = ctx_.type_resolver->find(id, id.name, range)) {
            return from_symbol(*qualified, id.name, range, use);
        }
        // `Color::Red`: an enumerator of a (scoped or unscoped) enum.
        const Symbol* const scope = ctx_.type_resolver->find_scope(id.scope, id.scope_class.get(), range);
        if (scope != nullptr && scope->kind == SymbolKind::Poisoned) {
            return nullptr;
        }
        if (scope != nullptr && scope->kind == SymbolKind::Type && types.is_enum(scope->type)) {
            for (const auto& [name, value] : types.enum_info(scope->type).enumerators) {
                if (name == id.name) {
                    return constant(scope->type, value, range);
                }
            }
            std::vector<std::string> names;
            for (const auto& [name, value] : types.enum_info(scope->type).enumerators) {
                names.push_back(name);
            }
            ctx_.report(DiagnosticFactory::no_member(range, types.name(scope->type), id.name,
                                                     NameSuggester::closest(id.name, names)));
            return nullptr;
        }
        if (scope != nullptr && scope->kind == SymbolKind::Type && types.is_record(scope->type) &&
            members_.find(types.info(scope->type).decl, id.name).kind != MemberResult::Kind::None) {
            const TypeRef owner = scope->type;
            const bool inside = ctx_.fn != nullptr && ctx_.fn->record && ctx_.fn->has_this;
            BExprPtr self;
            if (ctx_.unevaluated > 0 && !inside) {  // `decltype(Point::x)`, `sizeof(Point::x)`: there is no object
                auto nowhere = constant(types.pointer_to(owner), 0, range);
                self = make(owner, true, range, BDeref{std::move(nowhere), types.cells(owner)});
            } else {
                self = this_object(range);
            }
            if (!self) {
                return nullptr;
            }
            auto base = base_subobject(std::move(self), types.info(owner).decl);
            return member_of(std::move(base), id.name, range, range, false);
        }
        std::string name;
        for (const std::string& part : id.scope) {
            name += part + "::";
        }
        ctx_.report(DiagnosticFactory::unknown_identifier(range, name + id.name, std::nullopt));
        return nullptr;
    }

    Symbol* symbol = ctx_.symbols.lookup_local(id.name);
    if (symbol == nullptr && ctx_.fn != nullptr && ctx_.fn->record) {
        if (const Symbol* member = static_member(*ctx_.fn->record, id.name)) {
            return static_value(*member, id.name, range);
        }
        const MemberResult m = members_.find(*ctx_.fn->record, id.name);
        if (m.kind == MemberResult::Kind::Methods && use == Use::Value) {
            if (auto pointer = static_function(*m.methods, range)) {
                return std::move(*pointer);
            }
        }
        if (m.kind != MemberResult::Kind::None) {
            auto self = this_object(range);
            if (!self) {
                return nullptr;
            }
            if (m.kind == MemberResult::Kind::Methods) {
                const Severity severity = use == Use::Statement ? Severity::Warning : Severity::Error;
                ctx_.report(DiagnosticFactory::function_not_called(range, id.name, severity));
                return nullptr;
            }
            return member_of(std::move(self), id.name, range, range, false);
        }
        // A lambda that captured `this`: the members of the enclosing object.
        if (auto outer = captured_this(range)) {
            const TypeInfo pointer = types.info(outer->type);
            const std::uint32_t record = types.info(pointer.target).decl;
            const MemberResult om = members_.find(record, id.name);
            if (om.kind == MemberResult::Kind::Field) {
                BDeref deref;
                deref.cells = types.cells(pointer.target);
                deref.pointer = std::move(outer);
                auto object = make(pointer.target, true, range, std::move(deref));
                object->is_const = pointer.target_const;
                return member_of(std::move(object), id.name, range, range, false);
            }
            if (om.kind == MemberResult::Kind::Methods) {
                if (auto function = use == Use::Value ? static_function(*om.methods, range) : std::nullopt) {
                    return std::move(*function);
                }
                const Severity severity = use == Use::Statement ? Severity::Warning : Severity::Error;
                ctx_.report(DiagnosticFactory::function_not_called(range, id.name, severity));
                return nullptr;
            }
        }
    }
    if (symbol == nullptr) {
        symbol = find(id.name);
    }
    if (symbol == nullptr) {
        auto suggestion = ctx_.symbols.qualified_name(
            id.name, [](const Symbol& s) { return s.kind == SymbolKind::Variable || s.kind == SymbolKind::Constant; });
        if (!suggestion) {
            suggestion = NameSuggester::closest(id.name, value_names());
        }
        ctx_.report(DiagnosticFactory::unknown_identifier(range, id.name, suggestion));
        return nullptr;
    }
    return from_symbol(*symbol, id.name, range, use);
}

BExprPtr ExpressionBinder::from_symbol(Symbol& found, const std::string& name, SourceRange range, Use use) {
    Symbol* symbol = &found;
    const ast::Identifier id{name};
    ctx_.allow_library_name(symbol, range, name);
    switch (symbol->kind) {
        case SymbolKind::Variable: return variable(*symbol, id.name, range);
        case SymbolKind::Constant: return constant(symbol->type, symbol->value, range);
        case SymbolKind::Functions: {
            // A function's name as a value is a pointer to it (`auto f = twice;`,
            // `std::count_if(b, e, even)`): one ordinary function of the player's.
            if (use == Use::Value && symbol->templates.empty() && symbol->functions.size() == 1 &&
                !symbol->functions.front().host && !symbol->functions.front().intrinsic) {
                const std::uint32_t function = symbol->functions.front().id;
                if (!ctx_.functions[function].record) {
                    return function_pointer(function, range);
                }
                if (auto pointer = static_function({function}, range)) {
                    return std::move(*pointer);
                }
            }
            // `harvest;` is legal C++ that does nothing: warn, don't fail.
            const Severity severity = use == Use::Statement ? Severity::Warning : Severity::Error;
            ctx_.report(DiagnosticFactory::function_not_called(range, id.name, severity));
            return nullptr;
        }
        case SymbolKind::Type:
        case SymbolKind::Template:
        case SymbolKind::Namespace:
            ctx_.report(DiagnosticFactory::unsupported_syntax(range, "type name"));
            return nullptr;
        case SymbolKind::Poisoned: return nullptr;
    }
    return nullptr;
}

// =============================================================================
// Calls
// =============================================================================

BExprPtr ExpressionBinder::call_member_template(const ast::CallExpr& c, std::uint32_t record, SourceRange range) {
    std::vector<BExprPtr> args;
    args.reserve(c.args.size());
    for (const auto& arg : c.args) {
        args.push_back(bind(arg));
    }
    if (std::ranges::any_of(args, [](const BExprPtr& arg) { return arg == nullptr; })) {
        return nullptr;
    }
    auto instances = ctx_.templates->member_candidates(record, c.callee, {}, args, range);
    const bool own = ctx_.fn != nullptr && ctx_.fn->record == record;
    const bool has_object = ctx_.fn != nullptr && ctx_.fn->has_this && ctx_.fn->record &&
                            (own || ctx_.hierarchy.find_base(*ctx_.fn->record, record).has_value());
    if (!has_object) {
        std::erase_if(instances, [&](const Callee& i) { return !ctx_.functions[i.id].is_static; });
        return call_candidates(c.callee, instances, std::move(args), range, c.callee_range, nullptr, false);
    }
    auto self = this_object(range);
    if (self && !own) {
        self = base_subobject(std::move(self), record);
    }
    return self ? call_candidates(c.callee, {}, std::move(args), range, c.callee_range, std::move(self),
                                  c.scope.empty(), instances)
                : nullptr;
}

BExprPtr ExpressionBinder::call(const ast::CallExpr& c, SourceRange range) {
    const TypeTable& types = ctx_.types;
    if (c.concept_id) {
        return ctx_.templates->named_value(c, range);  // `Number<int>`, `pi<double>`
    }
    if (c.callee_expr) {
        if (const auto* m = std::get_if<ast::MemberExpr>(&c.callee_expr->node)) {
            return method_call(c, *m, range);
        }
        auto callee = bind(*c.callee_expr);
        if (!callee) {
            return nullptr;
        }
        return call_value(std::move(callee), c.args, range, c.callee_expr->range, false);
    }

    auto bind_args = [&]() -> std::optional<std::vector<BExprPtr>> {
        std::vector<BExprPtr> args;
        bool ok = true;
        for (const auto& a : c.args) {
            auto bound = bind(a);
            ok = ok && bound != nullptr;
            args.push_back(std::move(bound));
        }
        if (!ok) {
            return std::nullopt;
        }
        return args;
    };

    Symbol* qualified = c.scope.empty() ? nullptr : ctx_.type_resolver->find(c, c.callee, c.callee_range);
    if (qualified != nullptr && qualified->kind == SymbolKind::Poisoned) {
        return nullptr;
    }
    // std::move(x): x as an expiring object (it may be moved from).
    const bool std_scope = c.scope.size() == 1 && c.scope.front() == "std";
    // The library only has the one that moves a range: `std::move(first, last, out)`.
    const auto no_other_move = [&](const Symbol* s) {
        return s == nullptr || (s->kind == SymbolKind::Template && !s->templates.empty() &&
                                ctx_.templates->is_library_template(s->templates.front(), "move"));
    };
    if (c.callee == "move" && c.args.size() == 1 && c.template_args.empty() &&
        ((std_scope && no_other_move(qualified)) || (c.scope.empty() && no_other_move(ctx_.symbols.lookup("move"))))) {
        auto object = bind(c.args.front());
        if (object && object->lvalue) {
            object->expiring = true;
            object->range = range;
        }
        return object;
    }
    // std::forward<T>(x): x as it was given, an lvalue if T is a reference.
    if (c.callee == "forward" && c.args.size() == 1 && c.template_args.size() == 1 &&
        ((std_scope && qualified == nullptr) || (c.scope.empty() && ctx_.symbols.lookup("forward") == nullptr))) {
        const auto given = ctx_.type_resolver->resolve(c.template_args.front());
        if (!given || given->is_auto) {
            return nullptr;
        }
        auto object = bind(c.args.front());
        if (object && object->lvalue) {
            object->expiring = !types.is_reference(given->type) || types.is_rvalue_reference(given->type);
            object->range = range;
        }
        return object;
    }
    if (!c.template_args.empty() || c.empty_args) {
        auto args = bind_args();
        if (!args) {
            return nullptr;
        }
        if (auto element = tuple_get(c, *args, range)) {
            return element;
        }
        return ctx_.templates->call(c, std::move(*args), range);
    }
    // The prelude's raw storage (std::vector): freed without destructors.
    if (c.callee == "__cppi_deallocate" && c.scope.empty() && c.args.size() == 1 && ctx_.library_depth > 0) {
        return deallocate(bind(c.args.front()), range);
    }
    if (c.callee == "__cppi_thread_start" && c.scope.empty() && c.args.size() == 2 && ctx_.library_depth > 0) {
        return start_thread(c, range);
    }
    if (c.callee == "__cppi_invoke" && c.scope.empty() && !c.args.empty() && ctx_.library_depth > 0) {
        auto callee = bind(c.args.front());  // as std::invoke does: also `&Class::function`
        return callee ? call_value(std::move(callee), std::span(c.args).subspan(1), range, c.callee_range, true)
                      : nullptr;
    }

    if (!c.scope.empty() && qualified == nullptr) {
        // `Base::method(...)`: a non-virtual call to a base class member.
        const Symbol* const scope = ctx_.type_resolver->find_scope(c.scope, c.scope_class.get(), c.callee_range);
        if (scope != nullptr && scope->kind == SymbolKind::Poisoned) {
            return nullptr;
        }
        if (scope != nullptr && scope->kind == SymbolKind::Type && types.is_record(scope->type) && ctx_.fn != nullptr &&
            ctx_.fn->record) {
            const std::uint32_t owner = types.info(scope->type).decl;
            const MemberResult m = members_.find(owner, c.callee);
            if (m.kind == MemberResult::Kind::Methods) {
                auto args = bind_args();
                auto self = this_object(range);
                if (!args || !self) {
                    return nullptr;
                }
                auto base = base_subobject(std::move(self), owner);
                return call_candidates(c.callee, {}, std::move(*args), range, c.callee_range, std::move(base), false);
            }
        }
        if (scope != nullptr && scope->kind == SymbolKind::Type && types.is_record(scope->type) &&
            ctx_.templates->has_member_template(types.info(scope->type).decl, c.callee)) {
            return call_member_template(c, types.info(scope->type).decl, range);
        }
        ctx_.report(
            DiagnosticFactory::unknown_function(c.callee_range, c.scope.front() + "::" + c.callee, std::nullopt));
        return nullptr;
    }

    Symbol* symbol = qualified != nullptr ? qualified : ctx_.symbols.lookup_local(c.callee);
    if (symbol == nullptr && ctx_.fn != nullptr && ctx_.fn->record &&
        ctx_.templates->has_member_template(*ctx_.fn->record, c.callee)) {
        return call_member_template(c, *ctx_.fn->record, range);
    }
    if (symbol == nullptr && ctx_.fn != nullptr && ctx_.fn->record) {
        const MemberResult m = members_.find(*ctx_.fn->record, c.callee);
        if (m.kind == MemberResult::Kind::Methods && !ctx_.fn->has_this) {
            // In a static member function only static members can be called.
            std::vector<Callee> statics;
            for (const std::uint32_t id : *m.methods) {
                if (ctx_.functions[id].is_static) {
                    statics.push_back(Callee{false, id});
                }
            }
            if (statics.empty()) {
                ctx_.report(DiagnosticFactory::declaration_not_allowed(c.callee_range, "this"));
                return nullptr;
            }
            auto args = bind_args();
            if (!args) {
                return nullptr;
            }
            return call_candidates(c.callee, statics, std::move(*args), range, c.callee_range, nullptr, false);
        }
        if (m.kind == MemberResult::Kind::Methods) {
            auto args = bind_args();
            auto self = this_object(range);
            if (!args || !self) {
                return nullptr;
            }
            // Unqualified calls to virtual members dispatch dynamically.
            return call_candidates(c.callee, {}, std::move(*args), range, c.callee_range, std::move(self), true);
        }
        if (m.kind == MemberResult::Kind::Ambiguous) {
            ctx_.report(DiagnosticFactory::ambiguous_name(c.callee_range, c.callee));
            return nullptr;
        }
        bool is_field = m.kind == MemberResult::Kind::Field;
        // A lambda that captured `this`: the enclosing object's member functions.
        if (m.kind == MemberResult::Kind::None) {
            if (auto outer = captured_this(c.callee_range)) {
                const TypeInfo pointer = types.info(outer->type);
                const MemberResult om = members_.find(types.info(pointer.target).decl, c.callee);
                is_field = om.kind == MemberResult::Kind::Field;
                if (om.kind == MemberResult::Kind::Methods) {
                    auto args = bind_args();
                    if (!args) {
                        return nullptr;
                    }
                    BDeref deref;
                    deref.cells = types.cells(pointer.target);
                    deref.pointer = std::move(outer);
                    auto object = make(pointer.target, true, range, std::move(deref));
                    object->is_const = pointer.target_const;
                    return call_candidates(c.callee, {}, std::move(*args), range, c.callee_range, std::move(object),
                                           true);
                }
            }
        }
        // A data member that is a function pointer or a function object, `comp_(a, b)`, or what a lambda
        // captured: another lambda, a std::function.
        if (is_field) {
            auto object = identifier(ast::Identifier{c.callee}, c.callee_range, Use::Value);
            return object ? call_value(std::move(object), c.args, range, c.callee_range, false) : nullptr;
        }
    }
    if (symbol == nullptr) {
        symbol = find(c.callee);
    }
    // What the classes of the arguments bring; the library only leaves `swap` open to them.
    const auto associated = [&](const std::vector<BExprPtr>& args) {
        std::vector<Callee> found;
        if (qualified == nullptr && (ctx_.library_depth == 0 || c.callee == "swap")) {
            std::vector<const BExpr*> operands;
            operands.reserve(args.size());
            for (const auto& arg : args) {
                operands.push_back(arg.get());
            }
            add_associated(c.callee, operands, range, found);
        }
        return found;
    };
    if (symbol == nullptr && ctx_.symbols.names_function(c.callee)) {
        auto args = bind_args();
        if (!args) {
            return nullptr;
        }
        const std::vector<Callee> found = associated(*args);
        if (!found.empty()) {
            return call_candidates(c.callee, found, std::move(*args), range, c.callee_range, nullptr, false);
        }
    }
    if (symbol == nullptr) {
        auto names = ctx_.symbols.visible_names([](const Symbol& s) { return s.kind == SymbolKind::Functions; });
        if (ctx_.fn != nullptr && ctx_.fn->record) {
            for (const auto& [name, ids] : ctx_.types.record_at(*ctx_.fn->record).methods) {
                names.push_back(name);
            }
        }
        auto suggestion =
            ctx_.symbols.qualified_name(c.callee, [](const Symbol& s) { return s.kind == SymbolKind::Functions; });
        if (!suggestion) {
            suggestion = NameSuggester::closest(c.callee, names);
        }
        ctx_.report(DiagnosticFactory::unknown_function(c.callee_range, c.callee, suggestion));
        return nullptr;
    }
    ctx_.allow_library_name(symbol, c.callee_range, c.callee);
    switch (symbol->kind) {
        case SymbolKind::Functions: {
            auto args = bind_args();
            if (!args) {
                return nullptr;
            }
            // Ordinary functions and the instances of the templates that share their name.
            std::vector<const BExpr*> operands;
            for (const auto& arg : *args) {
                operands.push_back(arg.get());
            }
            std::vector<Callee> candidates;
            add_functions(symbol, operands, range, candidates);
            for (const Callee& found : associated(*args)) {
                if (std::ranges::find(candidates, found) == candidates.end()) {
                    candidates.push_back(found);
                }
            }
            return call_candidates(c.callee, candidates, std::move(*args), range, c.callee_range, nullptr, false);
        }
        case SymbolKind::Type: {
            auto args = bind_args();
            return args ? functional_cast(symbol->type, std::move(*args), range) : nullptr;
        }
        case SymbolKind::Template: {
            auto args = bind_args();
            if (!args || ctx_.templates == nullptr) {
                return nullptr;
            }
            if (ctx_.templates->function_templates_only(*symbol)) {
                std::vector<Callee> candidates = associated(*args);
                if (!candidates.empty()) {
                    std::vector<const BExpr*> operands;
                    for (const auto& arg : *args) {
                        operands.push_back(arg.get());
                    }
                    add_functions(symbol, operands, range, candidates);
                    return call_candidates(c.callee, candidates, std::move(*args), range, c.callee_range, nullptr,
                                           false);
                }
            }
            return ctx_.templates->call(c, std::move(*args), range);
        }
        case SymbolKind::Variable:
            if (types.is_function_pointer(symbol->type)) {
                // `f(3)` with `int (*f)(int)`: a call through the pointer.
                auto target = variable(*symbol, c.callee, c.callee_range);
                auto args = bind_args();
                if (!target || !args) {
                    return nullptr;
                }
                return indirect_call(to_rvalue(std::move(target)), std::move(*args), range);
            }
            if (types.is_record(symbol->type) && is_function_object(types.info(symbol->type).decl)) {
                // A function object: `f(x)` calls f.operator()(x).
                auto object = variable(*symbol, c.callee, c.callee_range);
                auto args = bind_args();
                if (!object || !args) {
                    return nullptr;
                }
                return call_function_object(std::move(object), std::move(*args), range, c.callee_range);
            }
            ctx_.report(DiagnosticFactory::not_callable(c.callee_range, c.callee));
            return nullptr;
        case SymbolKind::Constant:
        case SymbolKind::Namespace:
            ctx_.report(DiagnosticFactory::not_callable(c.callee_range, c.callee));
            return nullptr;
        case SymbolKind::Poisoned: return nullptr;
    }
    return nullptr;
}

BExprPtr ExpressionBinder::method_call(const ast::CallExpr& c, const ast::MemberExpr& callee, SourceRange range) {
    const TypeTable& types = ctx_.types;
    auto base = bind(*callee.base);
    if (!base) {
        return nullptr;
    }
    BExprPtr object;
    if (callee.arrow) {
        base = through_arrow(std::move(base), callee.base->range);
        if (!base) {
            return nullptr;
        }
        base = to_rvalue(std::move(base));
        if (!types.is_pointer(base->type) || !types.is_record(types.info(base->type).target)) {
            report_invalid_operands("->", *base, nullptr, callee.base->range);
            return nullptr;
        }
        const TypeInfo info = types.info(base->type);
        BDeref deref;
        deref.cells = types.cells(info.target);
        deref.pointer = std::move(base);
        object = make(info.target, true, callee.base->range, std::move(deref));
        object->is_const = info.target_const;
    } else {
        object = std::move(base);
    }
    if (!types.is_record(object->type)) {
        ctx_.report(
            DiagnosticFactory::no_member(callee.member_range, types.name(object->type), callee.member, std::nullopt));
        return nullptr;
    }
    const std::uint32_t record = types.info(object->type).decl;
    check_library_member(object->type, callee.member, callee.member_range);
    const MemberResult m = members_.find(record, callee.member);
    if (ctx_.templates->has_member_template(record, callee.member)) {
        std::vector<BExprPtr> args;
        for (const auto& a : c.args) {
            auto bound = bind(a);
            if (!bound) {
                return nullptr;
            }
            args.push_back(std::move(bound));
        }
        auto instances = ctx_.templates->member_candidates(record, callee.member, callee.template_args, args, range);
        return call_candidates(callee.member, {}, std::move(args), range, callee.member_range, std::move(object), true,
                               instances, !callee.template_args.empty());
    }
    if (!callee.template_args.empty()) {
        ctx_.report(DiagnosticFactory::template_deduction(callee.member_range, callee.member));
        return nullptr;
    }
    if (m.kind == MemberResult::Kind::None) {
        ctx_.report(DiagnosticFactory::no_member(
            callee.member_range, types.name(object->type), callee.member,
            NameSuggester::closest(callee.member, members_.names(types.info(object->type).decl))));
        return nullptr;
    }
    if (m.kind == MemberResult::Kind::Ambiguous) {
        ctx_.report(DiagnosticFactory::ambiguous_name(callee.member_range, callee.member));
        return nullptr;
    }
    if (m.kind == MemberResult::Kind::Field) {
        const TypeRef held = m.field->reference ? types.info(*m.field->reference).target : m.field->type;
        if (types.is_function_pointer(held)) {  // `obj.f(3)` calls through the member
            auto field = member(callee, callee.member_range);
            std::vector<BExprPtr> args;
            for (const auto& a : c.args) {
                auto bound = bind(a);
                if (!bound) {
                    return nullptr;
                }
                args.push_back(std::move(bound));
            }
            if (!field) {
                return nullptr;
            }
            return indirect_call(to_rvalue(std::move(field)), std::move(args), range);
        }
        // A data member that is a function object: `obj.comp(a, b)` calls obj.comp.operator().
        if (!types.is_record(held) || !is_function_object(types.info(held).decl)) {
            ctx_.report(DiagnosticFactory::not_callable(callee.member_range, callee.member));
            return nullptr;
        }
        auto field = member(callee, callee.member_range);
        std::vector<BExprPtr> args;
        for (const auto& a : c.args) {
            auto bound = bind(a);
            if (!bound) {
                return nullptr;
            }
            args.push_back(std::move(bound));
        }
        if (!field) {
            return nullptr;
        }
        return call_function_object(std::move(field), std::move(args), range, callee.member_range);
    }
    std::vector<BExprPtr> args;
    for (const auto& a : c.args) {
        auto bound = bind(a);
        if (!bound) {
            return nullptr;
        }
        args.push_back(std::move(bound));
    }
    return call_candidates(callee.member, {}, std::move(args), range, callee.member_range, std::move(object), true);
}

BExprPtr ExpressionBinder::range_limit(BExprPtr object, const std::string& name, SourceRange range) {
    const std::uint32_t record = ctx_.types.info(object->type).decl;
    if (members_.find(record, name).kind == MemberResult::Kind::None &&
        !ctx_.templates->has_member_template(record, name)) {
        std::vector<Callee> found;
        add_associated(name, {object.get()}, range, found);
        if (!found.empty()) {
            std::vector<BExprPtr> args;
            args.push_back(std::move(object));
            return call_candidates(name, found, std::move(args), range, range, nullptr, false);
        }
    }
    return call_method(std::move(object), name, {}, range);
}

BExprPtr ExpressionBinder::call_candidates(const std::string& name, const std::vector<Callee>& free_candidates,
                                           std::vector<BExprPtr> args, SourceRange range, SourceRange callee_range,
                                           BExprPtr object, bool dynamic, const std::vector<Callee>& member_templates,
                                           bool templates_only) {
    TypeTable& types = ctx_.types;
    std::vector<Callee> candidates = free_candidates;
    std::uint32_t owner = 0;  // record declaring the methods, when there is an object
    if (object) {
        MemberResult m = members_.find(types.info(object->type).decl, name);
        if (templates_only) {
            m = MemberResult{};
        }
        if (m.kind != MemberResult::Kind::Methods && member_templates.empty() && !templates_only &&
            ctx_.templates->has_member_template(types.info(object->type).decl, name)) {
            ctx_.report(DiagnosticFactory::no_matching_function(
                range, name == "operator()" ? types.name(object->type) : name, ctx_.overloads->describe(args)));
            return nullptr;
        }
        if (m.kind != MemberResult::Kind::Methods && member_templates.empty()) {
            ctx_.report(templates_only ? DiagnosticFactory::template_deduction(callee_range, name)
                                       : DiagnosticFactory::unknown_function(callee_range, name, std::nullopt));
            return nullptr;
        }
        owner = m.kind == MemberResult::Kind::Methods ? m.owner
                                                      : ctx_.functions[member_templates.front().id].record.value_or(0);
        // The object is an implicit argument: a const object can only use
        // const methods, and a non-const one prefers the non-const overload.
        std::vector<std::uint32_t> all_methods;
        if (m.kind == MemberResult::Kind::Methods) {
            all_methods = *m.methods;
        }
        for (const Callee& t : member_templates) {
            all_methods.push_back(t.id);
        }
        std::vector<std::uint32_t> methods;
        for (const std::uint32_t id : all_methods) {
            const FunctionInfo& fn = ctx_.functions[id];
            if (fn.is_constructor || fn.is_destructor || (object->is_const && !fn.is_const && !fn.is_static)) {
                continue;
            }
            methods.push_back(id);
        }
        for (const std::uint32_t id : methods) {
            const FunctionInfo& fn = ctx_.functions[id];
            const bool shadowed =
                !object->is_const && fn.is_const &&
                std::any_of(methods.begin(), methods.end(), [&](std::uint32_t other) {
                    const FunctionInfo& o = ctx_.functions[other];
                    return !o.is_const && std::ranges::equal(o.params, fn.params, [](const auto& x, const auto& y) {
                        return x.type == y.type;
                    });
                });
            if (!shadowed) {
                candidates.push_back(Callee{false, id});
            }
        }
        if (candidates.empty() && !all_methods.empty() && object->is_const) {
            ctx_.report(DiagnosticFactory::not_assignable(object->range, std::nullopt));
            return nullptr;
        }
    }
    auto chosen = ctx_.overloads->resolve(name, candidates, args, range);
    if (!chosen) {
        return nullptr;
    }
    auto prepared = ctx_.overloads->prepare(*chosen, std::move(args), range);
    if (!prepared) {
        return nullptr;
    }
    if (!object) {
        if (!chosen->host && !chosen->intrinsic) {
            const FunctionInfo& fn = ctx_.functions[chosen->id];
            if (fn.is_static && fn.record && !may_use(fn.access, *fn.record)) {
                ctx_.report(DiagnosticFactory::inaccessible_member(
                    callee_range, name, types.record_at(*fn.record).name,
                    fn.access == ast::Access::Private ? "private" : "protected"));
                return nullptr;
            }
        }
        return make_call(*chosen, std::move(*prepared), range);
    }

    const FunctionInfo& fn = ctx_.functions[chosen->id];
    const auto [access, holder] = access_of(chosen->id, owner);
    if (!may_use(access, holder)) {
        ctx_.report(DiagnosticFactory::inaccessible_member(callee_range, name, types.record_at(holder).name,
                                                           access == ast::Access::Private ? "private" : "protected"));
        return nullptr;
    }
    if (fn.is_static) {
        return make_call(*chosen, std::move(*prepared), range);  // no `this`
    }
    if (object->is_const && !fn.is_const && !fn.is_static) {
        ctx_.report(DiagnosticFactory::not_assignable(object->range, std::nullopt));
        return nullptr;
    }
    return call_on(std::move(object), *chosen, std::move(*prepared), range, dynamic);
}

std::pair<ast::Access, std::uint32_t> ExpressionBinder::access_of(std::uint32_t function,
                                                                  std::uint32_t found_in) const {
    const FunctionInfo& fn = ctx_.functions[function];
    const RecordInfo& info = ctx_.types.record_at(found_in);
    const auto taken = info.taken.find(fn.name);
    if (fn.record && *fn.record != found_in && taken != info.taken.end()) {
        return {taken->second, found_in};
    }
    return {fn.access, fn.record.value_or(found_in)};
}

BExprPtr ExpressionBinder::call_on(BExprPtr object, const Callee& callee, std::vector<BExprPtr> args, SourceRange range,
                                   bool dynamic) {
    // `this` points to the subobject of the class that declares the method.
    TypeTable& types = ctx_.types;
    const FunctionInfo& fn = ctx_.functions[callee.id];
    const std::uint32_t owner = fn.record.value_or(0);
    auto sub = base_subobject(std::move(object), owner);
    const bool is_const = sub->is_const;
    const TypeRef sub_type = sub->type;
    const SourceRange sub_range = sub->range;
    auto self = make(types.pointer_to(sub_type, is_const), false, sub_range, BAddressOf{std::move(sub)});
    std::vector<BExprPtr> all;
    all.push_back(std::move(self));
    for (auto& a : args) {
        all.push_back(std::move(a));
    }
    std::optional<std::uint32_t> slot;
    if (fn.is_virtual && dynamic) {
        const auto& own = types.record_at(owner).virtual_functions;
        for (std::uint32_t i = 0; i < own.size(); ++i) {
            if (own[i] == callee.id) {
                slot = i;
            }
        }
    }
    return make_call(callee, std::move(all), range, slot);
}

BExprPtr ExpressionBinder::heap_copy(BNew node, BExprPtr source, TypeRef type, bool is_const, SourceRange range) {
    // (p = new T, *p = source, p) with a frame cell for p.
    TypeTable& types = ctx_.types;
    const TypeRef pointer_type = types.pointer_to(type, is_const);
    BVar slot;
    slot.offset = ctx_.allocate_local(1);
    auto cell = [&]() { return make(types.pointer_to(type), true, range, slot); };
    BAssign store;
    store.kind = ScalarKind::Pointer;
    store.target = cell();
    store.value = make(types.pointer_to(type), false, range, std::move(node));
    auto allocate = make(types.pointer_to(type), true, range, std::move(store));
    BDeref deref;
    deref.cells = types.cells(type);
    deref.pointer = make(types.pointer_to(type), false, range, BLoad{cell()});
    BAssign copy;
    copy.target = make(type, true, range, std::move(deref));
    copy.value = std::move(source);
    copy.record_cells = types.cells(type);
    auto fill = make(type, true, range, std::move(copy));
    auto both = make(type, true, range, BComma{std::move(allocate), std::move(fill)});
    return make(pointer_type, false, range, BComma{std::move(both), make(pointer_type, false, range, BLoad{cell()})});
}

BExprPtr ExpressionBinder::new_from_list(BNew node, const ast::InitList& list, TypeRef type, bool is_const,
                                         SourceRange range) {
    // (p = new T, *p gets its values, p) with a frame cell for p.
    TypeTable& types = ctx_.types;
    const TypeRef pointer_type = types.pointer_to(type);
    BVar slot;
    slot.offset = ctx_.allocate_local(1);
    const auto pointer = [&] { return make(pointer_type, false, range, BLoad{make(pointer_type, true, range, slot)}); };
    BAssign store;
    store.kind = ScalarKind::Pointer;
    store.target = make(pointer_type, true, range, slot);
    store.value = make(pointer_type, false, range, std::move(node));
    BDeref object;
    object.cells = types.cells(type);
    object.pointer = pointer();
    BTemp fill;
    fill.offset = ctx_.allocate_local(1);
    if (!ctx_.initializers->initialize_list(make(type, true, range, std::move(object)), type, list, range,
                                            fill.init_stmts)) {
        return nullptr;
    }
    auto both =
        make(type, true, range,
             BComma{make(pointer_type, true, range, std::move(store)), make(type, true, range, std::move(fill))});
    auto given = pointer();
    given->type = types.pointer_to(type, is_const);
    const TypeRef result = given->type;
    return make(result, false, range, BComma{std::move(both), std::move(given)});
}

BExprPtr ExpressionBinder::requires_expr(const ast::RequiresExpr& r, SourceRange range) {
    // True if every requirement would compile; nothing inside is reported or run.
    if (!ctx_.features.allow(Feature::Concepts, range)) {
        return nullptr;
    }
    const TypeTable& types = ctx_.types;
    const detail::Trial trial(ctx_.sink);
    const std::size_t temps_mark = ctx_.fn->temporaries.size();
    ctx_.symbols.push(Scope::Kind::Block);
    bool ok = true;
    for (const auto& param : r.params) {
        auto resolved = ctx_.type_resolver->resolve(param->type, param->declarator);
        if (!resolved || resolved->is_auto || types.is_void(resolved->type)) {
            ok = false;
            break;
        }
        declare_parameter(param->declarator.name, *resolved);
    }
    for (const ast::Requirement& req : r.requirements) {
        if (!ok) {
            break;
        }
        switch (req.kind) {
            case ast::Requirement::Kind::Simple: ok = req.expr && bind(*req.expr, Use::Statement) != nullptr; break;
            case ast::Requirement::Kind::Compound: {
                auto e = req.expr ? bind(*req.expr, Use::Statement) : nullptr;
                ok = e != nullptr;
                if (ok && req.constraint) {
                    ok = ctx_.templates->concept_holds(*req.constraint, e->type, req.range).value_or(false);
                }
                break;
            }
            case ast::Requirement::Kind::Type:
                ok = req.type && ctx_.type_resolver->resolve(*req.type).has_value();
                break;
        }
    }
    ctx_.symbols.pop();
    ctx_.statements->drop_temporaries(temps_mark);
    return constant(TypeTable::kBool, ok && !trial.failed() ? 1 : 0, range);
}

void ExpressionBinder::declare_parameter(const std::string& name, const ResolvedType& type) {
    const TypeTable& types = ctx_.types;
    const bool reference = types.is_reference(type.type);
    Symbol symbol;
    symbol.kind = SymbolKind::Variable;
    symbol.reference = reference;
    symbol.rvalue_reference = types.is_rvalue_reference(type.type);
    symbol.type = reference ? types.info(type.type).target : type.type;
    symbol.is_const = reference ? types.info(type.type).target_const : type.is_const;
    symbol.offset = ctx_.allocate_local(reference ? 1 : std::max<std::uint32_t>(1, types.cells(symbol.type)));
    if (!name.empty()) {
        ctx_.symbols.current().add(name, symbol);
    }
}

bool ExpressionBinder::is_function_object(std::uint32_t record) const {
    return members_.find(record, "operator()").kind == MemberResult::Kind::Methods ||
           ctx_.templates->has_member_template(record, "operator()");
}

BExprPtr ExpressionBinder::call_value(BExprPtr callee, std::span<const ast::Expr> written, SourceRange range,
                                      SourceRange callee_range, bool invoked) {
    const TypeTable& types = ctx_.types;
    const bool pointer = types.is_function_pointer(callee->type);  // `(*f)(3)`, `table[i](3)`
    std::optional<std::uint32_t> member;
    if (invoked && types.is_record(callee->type)) {
        member = types.record(callee->type).member_function;
    }
    if (!pointer && !member && (!types.is_record(callee->type) || !is_function_object(types.info(callee->type).decl))) {
        ctx_.report(DiagnosticFactory::not_callable(callee_range, types.name(callee->type)));
        return nullptr;
    }
    std::vector<BExprPtr> args;
    for (const ast::Expr& argument : written) {
        args.push_back(bind(argument));
        if (!args.back()) {
            return nullptr;
        }
    }
    if (member) {
        return call_member(*member, std::move(args), range);
    }
    return pointer ? indirect_call(to_rvalue(std::move(callee)), std::move(args), range)
                   : call_function_object(std::move(callee), std::move(args), range, callee_range);
}

BExprPtr ExpressionBinder::call_member(std::uint32_t function, std::vector<BExprPtr> args, SourceRange range) {
    // [func.require]: the first argument is an object of the class, what converts to one, or a pointer to it.
    const TypeTable& types = ctx_.types;
    const FunctionInfo& fn = ctx_.functions[function];
    const std::uint32_t record = fn.record.value_or(0);
    const TypeRef owner = types.record_type(record);
    const auto is_object = [&](const BExpr& e) {
        return e.type == owner ||
               (types.is_record(e.type) && ctx_.hierarchy.find_base(types.info(e.type).decl, record).has_value());
    };
    const std::string given = ctx_.overloads->describe(args);
    BExprPtr object;
    if (!args.empty()) {
        object = std::move(args.front());
        args.erase(args.begin());
        if (!is_object(*object)) {
            object = convert_object(std::move(object), owner);  // std::ref(counter)
        }
        if (object && types.is_pointer(object->type)) {
            object = pointee(to_rvalue(std::move(object)), range);
        } else if (object && !is_object(*object) && types.is_record(object->type) &&
                   has_operator("operator*", *object, nullptr)) {
            object = call_operator("operator*", std::move(object), nullptr, range);  // a smart pointer
        }
    }
    if (!object || !is_object(*object)) {
        ctx_.report(DiagnosticFactory::no_matching_function(range, fn.display, given));
        return nullptr;
    }
    if (object->is_const && !fn.is_const) {
        ctx_.report(DiagnosticFactory::not_assignable(object->range, std::nullopt));
        return nullptr;
    }
    const Callee callee{false, function};
    if (!ctx_.overloads->resolve(fn.display, {callee}, args, range)) {
        return nullptr;
    }
    auto prepared = ctx_.overloads->prepare(callee, std::move(args), range);
    return prepared ? call_on(std::move(object), callee, std::move(*prepared), range, true) : nullptr;
}

BExprPtr ExpressionBinder::call_function_object(BExprPtr object, std::vector<BExprPtr> args, SourceRange range,
                                                SourceRange callee_range) {
    const std::uint32_t record = ctx_.types.info(object->type).decl;
    std::vector<Callee> instances;
    if (ctx_.templates->has_member_template(record, "operator()")) {  // generic lambdas
        instances = ctx_.templates->member_candidates(record, "operator()", {}, args, range);
    }
    return call_candidates("operator()", {}, std::move(args), range, callee_range, std::move(object), true, instances);
}

BExprPtr ExpressionBinder::create_object(TypeRef type, SourceRange range, bool named,
                                         const std::function<bool(BExprPtr target, std::vector<BStmt>& out)>& build) {
    const bool in_place = named && place_.expr != nullptr && place_.expr == current_ && place_.type == type;
    BTemp temp;
    temp.cells = in_place ? 1 : std::max<std::uint32_t>(1, ctx_.types.cells(type));
    temp.offset = ctx_.allocate_local(temp.cells);
    BVar slot;
    slot.offset = temp.offset;
    slot.cells = temp.cells;
    if (!build(in_place ? (*place_.target)() : make(type, true, range, slot), temp.init_stmts)) {
        return nullptr;
    }
    if (in_place) {
        place_.used = true;
    } else if (ctx_.initializers->needs_destruction(type)) {
        ctx_.fn->temporaries.push_back(FunctionContext::Temporary{temp.offset, type, {}});
        temp.init_stmts.push_back(ready(temp.offset, range));
    }
    auto e = make(type, true, range, std::move(temp));
    e->expiring = true;
    return e;
}

BExprPtr ExpressionBinder::bind_result(const ast::Expr& expr, TypeRef type, const std::function<BExprPtr()>& result,
                                       bool& in_place) {
    const Place outer = std::exchange(place_, Place{&expr, type, &result, false});
    auto value = bind(expr);
    in_place = std::exchange(place_, outer).used;
    if (!value || in_place || value->type != type) {
        return value;
    }
    if (auto* const call = std::get_if<BCall>(&value->node); call != nullptr && call->result_temp) {
        // The function called writes its result where this one has to.
        std::erase_if(ctx_.fn->temporaries,
                      [&](const FunctionContext::Temporary& t) { return t.offset == *call->result_temp; });
        call->result_temp.reset();
        call->result_target = result();
        in_place = true;
    }
    return value;
}

BExprPtr ExpressionBinder::functional_cast(TypeRef type, std::vector<BExprPtr> args, SourceRange range) {
    const TypeTable& types = ctx_.types;
    if (types.is_record(type)) {
        return construct_temporary(type, std::move(args), range, true);
    }
    if (args.empty() && types.is_scalar(type)) {
        return constant(type, 0, range);  // `T()` value-initializes: zero
    }
    if (args.size() != 1) {
        ctx_.report(DiagnosticFactory::cannot_convert(range, ctx_.overloads->describe(args), types.name(type)));
        return nullptr;
    }
    auto value = to_rvalue(std::move(args.front()));
    if (!ctx_.conversions.can_cast(*value, type)) {
        ctx_.report(DiagnosticFactory::cannot_convert(range, types.name(value->type), types.name(type)));
        return nullptr;
    }
    return ctx_.conversions.cast(std::move(value), type);
}

BExprPtr ExpressionBinder::construct_temporary(TypeRef type, std::vector<BExprPtr> args, SourceRange range,
                                               bool named) {
    return create_object(type, range, named, [&](BExprPtr target, std::vector<BStmt>& out) {
        return ctx_.initializers->construct(
            std::move(target), type, std::move(args), range, out,
            named ? InitializerBinder::Written::Value : InitializerBinder::Written::Copy);
    });
}

BExprPtr ExpressionBinder::list_temporary(TypeRef type, const ast::InitList& list, SourceRange range, bool named) {
    return create_object(type, range, named, [&](BExprPtr target, std::vector<BStmt>& out) {
        return ctx_.initializers->initialize_list(std::move(target), type, list, range, out);
    });
}

// =============================================================================
// Operators
// =============================================================================

void ExpressionBinder::add_functions(const Symbol* symbol, const std::vector<const BExpr*>& args, SourceRange range,
                                     std::vector<Callee>& out) const {
    if (symbol == nullptr || (symbol->kind != SymbolKind::Functions && symbol->kind != SymbolKind::Template)) {
        return;
    }
    const auto add = [&](const std::vector<Callee>& found) {
        for (const Callee& c : found) {
            if (std::ranges::find(out, c) == out.end()) {
                out.push_back(c);
            }
        }
    };
    add(symbol->functions);
    if (!symbol->templates.empty() && ctx_.templates != nullptr) {
        add(ctx_.templates->function_candidates(*symbol, args, range));
    }
}

void ExpressionBinder::add_associated(const std::string& name, const std::vector<const BExpr*>& args, SourceRange range,
                                      std::vector<Callee>& out) {
    const TypeTable& types = ctx_.types;
    std::vector<std::uint32_t> classes;
    std::vector<Scope*> spaces;
    const auto add_space = [&](Scope* space) {
        if (space != nullptr && std::ranges::find(spaces, space) == spaces.end()) {
            spaces.push_back(space);
        }
    };
    // The class, the one it is a member of, its bases and its template arguments.
    const auto visit = [&](const auto& self, TypeRef type) -> void {
        while (types.is_pointer(type) || types.is_reference(type) || types.is_array(type)) {
            type = types.info(type).target;
        }
        if (types.is_enum(type)) {
            add_space(types.enum_info(type).home);
        }
        if (!types.is_record(type) || std::ranges::find(classes, types.info(type).decl) != classes.end()) {
            return;
        }
        classes.push_back(types.info(type).decl);
        const RecordInfo& info = types.record(type);
        add_space(info.home);
        for (const BaseInfo& base : info.bases) {
            self(self, base.type);
        }
        if (info.outer) {
            self(self, types.record_type(*info.outer));
        }
        if (const auto origin = ctx_.templates->origin(type)) {
            for (const TypeRef arg : origin->second) {
                for (const TypeRef one : types.is_pack(arg) ? types.pack_elements(arg) : std::vector{arg}) {
                    self(self, types.plain(one));
                }
            }
        }
    };
    for (const BExpr* const arg : args) {
        visit(visit, arg->type);
    }
    for (Scope* const space : spaces) {
        add_functions(space->find(name), args, range, out);
    }
    for (const std::uint32_t record : classes) {
        for (const std::uint32_t id : types.record_at(record).friends) {
            const Callee callee{false, id};
            if (ctx_.functions[id].name == name && std::ranges::find(out, callee) == out.end()) {
                out.push_back(callee);
            }
        }
    }
}

std::vector<Callee> ExpressionBinder::free_operators(const std::string& name, const BExpr& lhs, const BExpr* rhs) {
    std::vector<Callee> out;
    // Operator templates are deduced from the operands, at the whole expression.
    std::vector<const BExpr*> operands{&lhs};
    SourceRange range = lhs.range;
    if (rhs != nullptr) {
        operands.push_back(rhs);
        range.end = rhs->range.end;
    }
    add_functions(ctx_.symbols.lookup(name), operands, range, out);
    add_associated(name, operands, range, out);
    return out;
}

ExpressionBinder::MemberOperators ExpressionBinder::member_operators(const std::string& name, const BExpr& lhs,
                                                                     const BExpr* rhs) {
    MemberOperators out;
    if (!ctx_.types.is_record(lhs.type)) {
        return out;
    }
    const std::uint32_t record = ctx_.types.info(lhs.type).decl;
    if (ctx_.templates->has_member_template(record, name)) {
        std::vector<const BExpr*> operands;
        if (rhs != nullptr) {
            operands.push_back(rhs);
        }
        out.instances = ctx_.templates->member_candidates(record, name, {}, operands, lhs.range);
    }
    std::vector<std::uint32_t> ids;
    if (const MemberResult found = members_.find(record, name); found.kind == MemberResult::Kind::Methods) {
        ids = *found.methods;
    }
    for (const Callee& instance : out.instances) {
        ids.push_back(instance.id);
    }
    for (const std::uint32_t id : ids) {
        const FunctionInfo& fn = ctx_.functions[id];
        const std::size_t most = fn.params.size();
        const std::size_t least = most - ctx_.overloads->defaults(Callee{false, id});
        // Without a right operand it may still be a postfix `operator++(int)`.
        if (rhs != nullptr ? (most < 1 || least > 1) : least > 1) {
            continue;
        }
        out.found = true;
        if (!lhs.is_const || fn.is_const) {
            out.best = std::min(
                out.best, rhs != nullptr ? ctx_.overloads->rank(*rhs, fn.params.front().type) : ConversionRank::Exact);
        }
    }
    return out;
}

bool ExpressionBinder::has_operator(const std::string& name, const BExpr& lhs, const BExpr* rhs) {
    const TypeTable& types = ctx_.types;
    const bool lhs_record = types.is_record(lhs.type);
    const bool rhs_record = rhs != nullptr && types.is_record(rhs->type);
    if (!lhs_record && !rhs_record) {
        return false;
    }
    if (member_operators(name, lhs, rhs).found) {
        return true;
    }
    // Only an operator that takes these operands counts: std::string's
    // operator< is visible inside the library, but says nothing about a pair.
    const auto viable = [&](const Callee& c) {
        const std::vector<TypeRef> params = ctx_.overloads->param_types(c);
        // A unary operator may be a postfix `operator++(T&, int)`: its int is not an operand.
        const std::size_t count = rhs != nullptr ? 2 : 1;
        if (params.size() < count || params.size() - ctx_.overloads->defaults(c) > 2) {
            return false;
        }
        return ctx_.overloads->rank(lhs, params[0]) != ConversionRank::None &&
               (rhs == nullptr || ctx_.overloads->rank(*rhs, params[1]) != ConversionRank::None);
    };
    const std::vector<Callee> candidates = free_operators(name, lhs, rhs);
    return std::any_of(candidates.begin(), candidates.end(), viable);
}

BExprPtr ExpressionBinder::call_operator(const std::string& name, BExprPtr lhs, BExprPtr rhs, SourceRange range) {
    const MemberOperators members = member_operators(name, *lhs, rhs.get());
    std::vector<Callee> candidates;
    if (members.best > ConversionRank::Promotion) {
        candidates = free_operators(name, *lhs, rhs.get());
    }
    if (members.found) {
        // The ones declared outside the class take part too: the closest to the right operand wins.
        const auto closer = [&](const Callee& c) {
            const std::vector<TypeRef> params = ctx_.overloads->param_types(c);
            return params.size() == (rhs ? 2U : 1U) &&
                   ctx_.overloads->rank(*lhs, params[0]) < ConversionRank::UserDefined &&
                   (!rhs || ctx_.overloads->rank(*rhs, params[1]) < members.best);
        };
        if (std::ranges::none_of(candidates, closer)) {
            std::vector<BExprPtr> args;
            if (rhs) {
                args.push_back(std::move(rhs));
            }
            return call_candidates(name, {}, std::move(args), range, range, std::move(lhs), true, members.instances);
        }
    }
    std::vector<BExprPtr> args;
    args.push_back(std::move(lhs));
    if (rhs) {
        args.push_back(std::move(rhs));
    }
    return call_candidates(name, candidates, std::move(args), range, range, nullptr, false);
}

void ExpressionBinder::report_invalid_operands(std::string_view op, const BExpr& lhs, const BExpr* rhs,
                                               SourceRange range) {
    // A class without the operator: say so, rather than which operands are wrong.
    // Not for pointer arithmetic with a class (`ptr + p`), nor for unary & (taking
    // the address of something that is not an lvalue): the operator is not what is missing.
    const bool pointer = ctx_.types.is_pointer(lhs.type) || (rhs != nullptr && ctx_.types.is_pointer(rhs->type));
    const bool overloadable =
        op != "?:" && op != "->" && op != "delete" && op != "delete[]" && !pointer && (op != "&" || rhs != nullptr);
    const BExpr* record = nullptr;
    if (ctx_.types.is_record(lhs.type)) {
        record = &lhs;
    } else if (rhs != nullptr && ctx_.types.is_record(rhs->type)) {
        record = rhs;
    }
    if (overloadable && record != nullptr) {
        ctx_.report(DiagnosticFactory::no_operator(range, op, ctx_.types.name(record->type)));
        if (ctx_.library_depth > 0 && !ctx_.library_entry.empty() && ctx_.library_site.begin.line != 0) {
            ctx_.report(DiagnosticFactory::instantiated_from(ctx_.library_site, ctx_.library_entry));
        }
        return;
    }
    ctx_.report(DiagnosticFactory::invalid_operands(
        range, op, ctx_.types.name(lhs.type),
        rhs != nullptr ? std::optional<std::string>(ctx_.types.name(rhs->type)) : std::nullopt));
}

bool ExpressionBinder::check_modifiable(const BExpr& target, const ast::Expr& source) {
    std::optional<std::string> name;
    if (const auto* id = std::get_if<ast::Identifier>(&source.node); id != nullptr && target.is_const) {
        name = id->name;
    }
    if (!target.lvalue || target.is_const || ctx_.types.is_array(target.type)) {
        ctx_.report(DiagnosticFactory::not_assignable(source.range, name));
        return false;
    }
    return true;
}

std::optional<BExprPtr> ExpressionBinder::static_function(const std::vector<std::uint32_t>& functions,
                                                          SourceRange range) {
    if (functions.size() != 1 || !ctx_.functions[functions.front()].is_static) {
        return std::nullopt;
    }
    const FunctionInfo& fn = ctx_.functions[functions.front()];
    const std::uint32_t record = fn.record.value_or(0);
    if (!may_use(fn.access, record)) {
        ctx_.report(
            DiagnosticFactory::inaccessible_member(range, fn.name, ctx_.types.record_at(record).name,
                                                   fn.access == ast::Access::Private ? "private" : "protected"));
        return nullptr;
    }
    return function_pointer(functions.front(), range);
}

std::optional<BExprPtr> ExpressionBinder::member_pointer(const ast::Identifier& id, SourceRange range) {
    if (id.scope.empty() || ctx_.fn == nullptr) {
        return std::nullopt;
    }
    const Symbol* const symbol = ctx_.type_resolver->find_scope(id.scope, id.scope_class.get(), range);
    if (symbol != nullptr && symbol->kind == SymbolKind::Poisoned) {
        return nullptr;
    }
    if (symbol == nullptr || symbol->kind != SymbolKind::Type || !ctx_.types.is_record(symbol->type)) {
        return std::nullopt;
    }
    const std::uint32_t record = ctx_.types.info(symbol->type).decl;
    const MemberResult found = members_.find(record, id.name);
    if (found.kind == MemberResult::Kind::Field) {
        ctx_.report(DiagnosticFactory::unsupported_syntax(range, "pointer to a data member"));
        return nullptr;
    }
    if (found.kind != MemberResult::Kind::Methods) {
        return std::nullopt;
    }
    std::vector<std::uint32_t> functions = *found.methods;
    std::erase_if(functions, [&](std::uint32_t function) { return ctx_.functions[function].is_static; });
    if (functions.empty()) {
        return std::nullopt;
    }
    const std::string name = id.scope.back() + "::" + id.name;
    if (functions.size() > 1) {  // nothing says which one
        ctx_.report(DiagnosticFactory::ambiguous_name(range, name));
        return nullptr;
    }
    const auto [access, holder] = access_of(functions.front(), found.owner);
    if (!may_use(access, holder)) {
        ctx_.report(DiagnosticFactory::inaccessible_member(range, id.name, ctx_.types.record_at(holder).name,
                                                           access == ast::Access::Private ? "private" : "protected"));
        return nullptr;
    }
    ctx_.bodies->use(functions.front(), range);
    ctx_.called.insert(functions.front());  // it may be called: an undefined one is an error
    const TypeRef type = ctx_.declarations->member_pointer(functions.front(), range);
    BTemp temp;
    temp.cells = ctx_.types.cells(type);
    temp.offset = ctx_.allocate_local(temp.cells);
    auto pointer = make(type, true, range, std::move(temp));
    pointer->expiring = true;
    return pointer;
}

BExprPtr ExpressionBinder::pointee(BExprPtr pointer, SourceRange range) const {
    const TypeInfo info = ctx_.types.info(pointer->type);
    BDeref deref;
    deref.cells = ctx_.types.cells(info.target);
    deref.pointer = std::move(pointer);
    auto object = make(info.target, true, range, std::move(deref));
    object->is_const = info.target_const;
    return object;
}

BExprPtr ExpressionBinder::unary(const ast::UnaryExpr& u, SourceRange range) {
    TypeTable& types = ctx_.types;
    if (u.op == ast::UnaryOp::AddressOf) {
        if (const auto* id = std::get_if<ast::Identifier>(&u.operand->node)) {
            if (auto pointer = member_pointer(*id, range)) {
                return std::move(*pointer);
            }
        }
        auto operand = bind(*u.operand);
        if (!operand) {
            return nullptr;
        }
        if (!operand->lvalue && types.is_function_pointer(operand->type)) {
            return operand;  // `&twice`: the function's address, as `twice` is
        }
        if (!operand->lvalue) {
            report_invalid_operands("&", *operand, nullptr, range);
            return nullptr;
        }
        const TypeRef pointer = types.pointer_to(operand->type, operand->is_const);
        return make(pointer, false, range, BAddressOf{std::move(operand)});
    }
    auto operand = bind(*u.operand);
    if (!operand) {
        return nullptr;
    }
    if (types.is_record(operand->type)) {
        const std::string name = "operator" + std::string(OperatorText::of(u.op));
        if (has_operator(name, *operand, nullptr)) {
            return call_operator(name, std::move(operand), nullptr, range);
        }
        // A class that converts: `!ready`, `-number`.
        const bool condition =
            u.op == ast::UnaryOp::Not && ctx_.overloads->converts_by_operator(operand->type, TypeTable::kBool, true);
        if (!condition) {
            operand = u.op == ast::UnaryOp::Deref ? std::move(operand) : to_number(std::move(operand));
            if (!operand) {
                return nullptr;
            }
            if (types.is_record(operand->type)) {
                report_invalid_operands(OperatorText::of(u.op), *operand, nullptr, range);
                return nullptr;
            }
        }
    }
    operand = to_rvalue(std::move(operand));
    if (u.op == ast::UnaryOp::Deref) {
        if (types.is_function_pointer(operand->type)) {
            return to_rvalue(std::move(operand));  // `*f` is the function, which decays back to `f`
        }
        if (!types.is_pointer(operand->type) || types.is_void_pointer(operand->type)) {
            report_invalid_operands("*", *operand, nullptr, range);
            return nullptr;
        }
        return pointee(std::move(operand), range);
    }
    if (u.op == ast::UnaryOp::Not) {
        auto cond = to_condition(std::move(operand));
        if (!cond) {
            return nullptr;
        }
        if (auto* c = std::get_if<BConst>(&cond->node)) {
            return constant(TypeTable::kBool, c->bits == 0 ? 1 : 0, range);
        }
        return make(TypeTable::kBool, false, range, BUnary{UnOp::Not, ScalarKind::Int32, std::move(cond)});
    }
    const bool integral_only = u.op == ast::UnaryOp::BitNot;
    if (!(integral_only ? types.is_integral(operand->type) : types.is_arithmetic(operand->type))) {
        report_invalid_operands(OperatorText::of(u.op), *operand, nullptr, range);
        return nullptr;
    }
    const TypeRef type = ctx_.conversions.promoted(operand->type);
    operand = ctx_.conversions.convert(std::move(operand), type);
    if (u.op == ast::UnaryOp::Plus) {
        operand->range = range;
        return operand;
    }
    const ScalarKind kind = ImplicitConversions::scalar_kind(types, type);
    if (auto* c = std::get_if<BConst>(&operand->node); c != nullptr && u.op == ast::UnaryOp::Minus) {
        if (kind == ScalarKind::Double) {
            return constant(type, std::bit_cast<std::int64_t>(-std::bit_cast<double>(c->bits)), range);
        }
        if (kind == ScalarKind::UInt32 || kind == ScalarKind::UInt64) {  // wraps modulo 2^bits
            const std::uint64_t wrapped = 0 - static_cast<std::uint64_t>(c->bits);
            return constant(
                type, static_cast<std::int64_t>(kind == ScalarKind::UInt32 ? wrapped & 0xFFFFFFFFU : wrapped), range);
        }
        const std::int64_t negated = c->bits == std::numeric_limits<std::int64_t>::min() ? c->bits : -c->bits;
        if (kind == ScalarKind::Int64 || detail::CheckedArithmetic::fits_int32(negated)) {
            if (c->bits != std::numeric_limits<std::int64_t>::min()) {
                return constant(type, negated, range);
            }
        }
    }
    const UnOp op = u.op == ast::UnaryOp::Minus ? UnOp::Neg : UnOp::BitNot;
    return make(type, false, range, BUnary{op, kind, std::move(operand)});
}

BExprPtr ExpressionBinder::binary(const ast::BinaryExpr& b, SourceRange range) {
    const TypeTable& types = ctx_.types;
    if (b.op == ast::BinaryOp::Comma) {
        auto lhs = bind(*b.lhs, Use::Statement);
        auto rhs = bind(*b.rhs);
        if (!lhs || !rhs) {
            return nullptr;
        }
        const TypeRef type = rhs->type;
        const bool lvalue = rhs->lvalue;
        const bool is_const = rhs->is_const;
        auto e = make(type, lvalue, range, BComma{std::move(lhs), std::move(rhs)});
        e->is_const = is_const;
        return e;
    }
    if (b.op == ast::BinaryOp::LogicalAnd || b.op == ast::BinaryOp::LogicalOr) {
        auto lhs = bind_condition(*b.lhs);
        OptionalPart second(ctx_.fn);
        const std::size_t mark = ctx_.fn != nullptr ? ctx_.fn->temporaries.size() : 0;
        auto rhs = bind_condition(*b.rhs);
        second.claim(mark);
        if (!lhs || !rhs) {
            return nullptr;
        }
        return make(TypeTable::kBool, false, range,
                    BLogical{b.op == ast::BinaryOp::LogicalAnd, second.pending(std::move(lhs)),
                             second.entered(std::move(rhs))});
    }
    auto lhs = bind(*b.lhs);
    auto rhs = bind(*b.rhs);
    if (!lhs || !rhs) {
        return nullptr;
    }
    const std::string name = "operator" + std::string(OperatorText::of(b.op));
    const bool records = types.is_record(lhs->type) || types.is_record(rhs->type);
    if (b.op == ast::BinaryOp::ThreeWay) {
        return three_way(std::move(lhs), std::move(rhs), range);
    }
    if (records && has_operator(name, *lhs, rhs.get())) {
        return call_operator(name, std::move(lhs), std::move(rhs), range);
    }
    // C++20 rewritten candidates ([over.match.oper]): `a < b` as `(a <=> b) < 0`,
    // and `a != b` as `!(a == b)`, when the class has only those operators.
    if (records && ctx_.features.standard_allows(Feature::ThreeWayComparison)) {
        const bool relational = b.op == ast::BinaryOp::Lt || b.op == ast::BinaryOp::Gt || b.op == ast::BinaryOp::Le ||
                                b.op == ast::BinaryOp::Ge;
        if (relational && has_operator("operator<=>", *lhs, rhs.get())) {
            auto order = call_operator("operator<=>", std::move(lhs), std::move(rhs), range);
            if (!order) {
                return nullptr;
            }
            return call_operator(name, std::move(order), constant(TypeTable::kInt, 0, range), range);
        }
        if (b.op == ast::BinaryOp::Ne && has_operator("operator==", *lhs, rhs.get())) {
            auto equal = to_condition(call_operator("operator==", std::move(lhs), std::move(rhs), range));
            if (!equal) {
                return nullptr;
            }
            return make(TypeTable::kBool, false, range, BUnary{UnOp::Not, ScalarKind::Int32, std::move(equal)});
        }
    }
    // Built-in operators accept classes that convert to a number.
    lhs = to_number(std::move(lhs));
    rhs = to_number(std::move(rhs));
    if (!lhs || !rhs) {
        return nullptr;
    }
    return arithmetic(b.op, to_rvalue(std::move(lhs)), to_rvalue(std::move(rhs)), range);
}

BExprPtr ExpressionBinder::three_way(BExprPtr lhs, BExprPtr rhs, SourceRange range) {
    // `a <=> b` (C++20): a class's operator<=>, or for numbers std::strong_ordering
    // (integers) or std::partial_ordering (floating point), from the prelude.
    const TypeTable& types = ctx_.types;
    if (!ctx_.features.allow(Feature::ThreeWayComparison, range)) {
        return nullptr;
    }
    if (types.is_record(lhs->type) || types.is_record(rhs->type)) {
        if (!has_operator("operator<=>", *lhs, rhs.get())) {
            report_invalid_operands("<=>", *lhs, rhs.get(), range);
            return nullptr;
        }
        return call_operator("operator<=>", std::move(lhs), std::move(rhs), range);
    }
    lhs = to_rvalue(std::move(lhs));
    rhs = to_rvalue(std::move(rhs));
    if (!lhs || !rhs) {
        return nullptr;
    }
    if (!types.is_arithmetic(lhs->type) || !types.is_arithmetic(rhs->type)) {
        report_invalid_operands("<=>", *lhs, rhs.get(), range);
        return nullptr;
    }
    const bool floating = types.kind(lhs->type) == TypeKind::Double || types.kind(rhs->type) == TypeKind::Double;
    const char* helper = floating ? "__cppi_three_way_floating" : "__cppi_three_way";
    Symbol* symbol = ctx_.symbols.lookup_qualified({"std"}, helper);
    if (symbol == nullptr || symbol->kind != SymbolKind::Functions) {
        ctx_.report(DiagnosticFactory::unsupported_syntax(range, "<=>"));
        return nullptr;
    }
    std::vector<BExprPtr> args;
    args.push_back(std::move(lhs));
    args.push_back(std::move(rhs));
    return call_candidates(helper, symbol->functions, std::move(args), range, range, nullptr, false);
}

BExprPtr ExpressionBinder::arithmetic(ast::BinaryOp op, BExprPtr lhs, BExprPtr rhs, SourceRange range) {
    const TypeTable& types = ctx_.types;
    const bool lp = types.is_pointer(lhs->type);
    const bool rp = types.is_pointer(rhs->type);

    // Pointer arithmetic.
    if ((op == ast::BinaryOp::Add || op == ast::BinaryOp::Sub) && (lp || rp)) {
        if (types.is_void_pointer(lhs->type) || types.is_void_pointer(rhs->type)) {
            report_invalid_operands(OperatorText::of(op), *lhs, rhs.get(), range);
            return nullptr;
        }
        if (lp && rp && op == ast::BinaryOp::Sub && types.info(lhs->type).target == types.info(rhs->type).target) {
            const std::uint32_t elem = std::max<std::uint32_t>(1, types.cells(types.info(lhs->type).target));
            return make(TypeTable::kLong, false, range,
                        BBinary{BinOp::PtrDiff, ScalarKind::Pointer, std::move(lhs), std::move(rhs), elem});
        }
        if (rp && !lp && op == ast::BinaryOp::Add) {
            std::swap(lhs, rhs);
        }
        if (types.is_pointer(lhs->type) && types.is_integral(rhs->type)) {
            const TypeRef type = lhs->type;
            const std::uint32_t elem = std::max<std::uint32_t>(1, types.cells(types.info(type).target));
            rhs = ctx_.conversions.convert(std::move(rhs), TypeTable::kLong);
            return make(type, false, range,
                        BBinary{op == ast::BinaryOp::Add ? BinOp::PtrAdd : BinOp::PtrSub, ScalarKind::Pointer,
                                std::move(lhs), std::move(rhs), elem});
        }
        report_invalid_operands(OperatorText::of(op), *lhs, rhs.get(), range);
        return nullptr;
    }

    if (is_comparison(op)) {
        const bool lnull = ImplicitConversions::is_null_pointer_constant(*lhs, types);
        const bool rnull = ImplicitConversions::is_null_pointer_constant(*rhs, types);
        const bool pointers =
            (lp || types.kind(lhs->type) == TypeKind::Nullptr) && (rp || types.kind(rhs->type) == TypeKind::Nullptr);
        if ((lp && (rp || rnull)) || (rp && lnull) || pointers) {
            if (lp && rp && types.info(lhs->type).target != types.info(rhs->type).target &&
                ctx_.conversions.rank(*rhs, lhs->type) == ConversionRank::None &&
                ctx_.conversions.rank(*lhs, rhs->type) == ConversionRank::None) {
                report_invalid_operands(OperatorText::of(op), *lhs, rhs.get(), range);
                return nullptr;
            }
            if (lp && rp && lhs->type != rhs->type) {
                if (ctx_.conversions.rank(*rhs, lhs->type) != ConversionRank::None) {
                    rhs = ctx_.conversions.convert(std::move(rhs), lhs->type);
                } else {
                    lhs = ctx_.conversions.convert(std::move(lhs), rhs->type);
                }
            }
            return make(TypeTable::kBool, false, range,
                        BBinary{to_binop(op), ScalarKind::Pointer, std::move(lhs), std::move(rhs), 1});
        }
        if (types.is_scoped_enum(lhs->type) && lhs->type == rhs->type) {
            return make(TypeTable::kBool, false, range,
                        BBinary{to_binop(op), ScalarKind::Int32, std::move(lhs), std::move(rhs), 1});
        }
    }

    const bool integral_only = op == ast::BinaryOp::Mod || op == ast::BinaryOp::Shl || op == ast::BinaryOp::Shr ||
                               op == ast::BinaryOp::BitAnd || op == ast::BinaryOp::BitOr || op == ast::BinaryOp::BitXor;
    const bool ok = integral_only ? types.is_integral(lhs->type) && types.is_integral(rhs->type)
                                  : types.is_arithmetic(lhs->type) && types.is_arithmetic(rhs->type);
    if (!ok) {
        report_invalid_operands(OperatorText::of(op), *lhs, rhs.get(), range);
        return nullptr;
    }
    TypeRef common = 0;
    if (op == ast::BinaryOp::Shl || op == ast::BinaryOp::Shr) {
        common = ctx_.conversions.promoted(lhs->type);
        lhs = ctx_.conversions.convert(std::move(lhs), common);
        const TypeRef promoted_rhs = ctx_.conversions.promoted(rhs->type);
        rhs = ctx_.conversions.convert(std::move(rhs), promoted_rhs);
        if (types.kind(rhs->type) != types.kind(common)) {
            rhs = ctx_.conversions.convert(std::move(rhs), common);
        }
    } else {
        common = ctx_.conversions.common_arithmetic(lhs->type, rhs->type);
        lhs = ctx_.conversions.convert(std::move(lhs), common);
        rhs = ctx_.conversions.convert(std::move(rhs), common);
    }
    const ScalarKind kind = ImplicitConversions::scalar_kind(types, common);
    const TypeRef result = is_comparison(op) ? TypeTable::kBool : common;
    return make(result, false, range, BBinary{to_binop(op), kind, std::move(lhs), std::move(rhs), 1});
}

BExprPtr ExpressionBinder::assign(const ast::AssignExpr& a, SourceRange range) {
    const TypeTable& types = ctx_.types;
    auto target = bind(*a.lhs);
    if (!target) {
        return nullptr;
    }
    if (!check_modifiable(*target, *a.lhs)) {
        return nullptr;
    }
    const TypeRef type = target->type;

    if (types.is_record(type)) {
        const std::string name = "operator" + (a.op ? std::string(OperatorText::of(*a.op)) : std::string()) + "=";
        if (members_.find(types.info(type).decl, name).kind == MemberResult::Kind::Methods ||
            ctx_.templates->has_member_template(types.info(type).decl, name)) {
            auto value = bind(*a.rhs);
            if (!value) {
                return nullptr;
            }
            return call_operator(name, std::move(target), std::move(value), range);
        }
        if (a.op) {
            auto value = bind(*a.rhs);
            if (value && has_operator(name, *target, value.get())) {
                return call_operator(name, std::move(target), std::move(value), range);
            }
            report_invalid_operands(name.substr(8), *target, value.get(), range);
            return nullptr;
        }
        const auto* const braces = std::get_if<ast::InitList>(&a.rhs->node);
        auto value = braces != nullptr ? list_temporary(type, *braces, a.rhs->range, false) : bind(*a.rhs);
        if (!value) {
            return nullptr;
        }
        if (types.is_record(value->type) && value->type != type &&
            ctx_.hierarchy.find_base(types.info(value->type).decl, types.info(type).decl)) {
            value = base_subobject(std::move(value), types.info(type).decl);
        }
        if (value->type != type) {  // what an implicit conversion makes of it
            if (ctx_.overloads->rank(*value, type) == ConversionRank::None) {
                ctx_.report(DiagnosticFactory::cannot_convert(a.rhs->range, types.name(value->type), types.name(type)));
                return nullptr;
            }
            value = convert_object(std::move(value), type);
            if (value && value->type != type) {
                std::vector<BExprPtr> one;
                one.push_back(std::move(value));
                value = construct_temporary(type, std::move(one), a.rhs->range);
            }
            if (!value) {
                return nullptr;
            }
        }
        BAssign assign;
        assign.target = std::move(target);
        assign.value = std::move(value);
        assign.record_cells = types.cells(type);
        return make(type, true, range, std::move(assign));
    }

    auto value = bind_rvalue(*a.rhs);
    if (!value) {
        return nullptr;
    }
    BAssign assign;
    if (!a.op) {
        value = convert_to(std::move(value), type);
        if (!value) {
            return nullptr;
        }
        assign.kind = ImplicitConversions::scalar_kind(types, type);
        assign.target = std::move(target);
        assign.value = std::move(value);
        return make(type, true, range, std::move(assign));
    }

    const ast::BinaryOp op = *a.op;
    if (types.is_pointer(type) && (op == ast::BinaryOp::Add || op == ast::BinaryOp::Sub) &&
        types.is_integral(value->type) && !types.is_void_pointer(type)) {
        assign.op = op == ast::BinaryOp::Add ? BinOp::PtrAdd : BinOp::PtrSub;
        assign.kind = ScalarKind::Pointer;
        assign.elem_cells = std::max<std::uint32_t>(1, types.cells(types.info(type).target));
        assign.value = ctx_.conversions.convert(std::move(value), TypeTable::kLong);
        assign.target = std::move(target);
        return make(type, true, range, std::move(assign));
    }
    const bool integral_only = op == ast::BinaryOp::Mod || op == ast::BinaryOp::Shl || op == ast::BinaryOp::Shr ||
                               op == ast::BinaryOp::BitAnd || op == ast::BinaryOp::BitOr || op == ast::BinaryOp::BitXor;
    const bool ok = integral_only ? types.is_integral(type) && types.is_integral(value->type)
                                  : types.is_arithmetic(type) && types.is_arithmetic(value->type);
    if (!ok) {
        report_invalid_operands(std::string(OperatorText::of(op)) + "=", *target, value.get(), range);
        return nullptr;
    }
    const TypeRef common = (op == ast::BinaryOp::Shl || op == ast::BinaryOp::Shr)
                               ? ctx_.conversions.promoted(type)
                               : ctx_.conversions.common_arithmetic(type, value->type);
    // Conversions of the target's value into the computation type and back.
    assign.load_conv = ctx_.conversions.steps(type, common);
    assign.store_conv = ctx_.conversions.steps(common, type);
    assign.op = to_binop(op);
    assign.kind = ImplicitConversions::scalar_kind(types, common);
    assign.value = ctx_.conversions.convert(std::move(value), common);
    assign.target = std::move(target);
    return make(type, true, range, std::move(assign));
}

BExprPtr ExpressionBinder::inc_dec(const ast::IncDecExpr& e, SourceRange range) {
    const TypeTable& types = ctx_.types;
    auto target = bind(*e.operand);
    if (!target) {
        return nullptr;
    }
    if (types.is_record(target->type)) {
        const std::string name = e.increment ? "operator++" : "operator--";
        if (!has_operator(name, *target, nullptr)) {
            report_invalid_operands(e.increment ? "++" : "--", *target, nullptr, range);
            return nullptr;
        }
        // Postfix forms take a dummy int argument.
        BExprPtr dummy = e.prefix ? nullptr : constant(TypeTable::kInt, 0, range);
        return call_operator(name, std::move(target), std::move(dummy), range);
    }
    if (!check_modifiable(*target, *e.operand)) {
        return nullptr;
    }
    const TypeRef type = target->type;
    if (types.kind(type) == TypeKind::Bool || types.is_void_pointer(type) ||
        !(types.is_arithmetic(type) || types.is_pointer(type))) {
        report_invalid_operands(e.increment ? "++" : "--", *target, nullptr, range);
        return nullptr;
    }
    BIncDec inc;
    inc.increment = e.increment;
    inc.prefix = e.prefix;
    inc.kind = ImplicitConversions::scalar_kind(types, type);
    if (types.is_pointer(type)) {
        inc.elem_cells = std::max<std::uint32_t>(1, types.cells(types.info(type).target));
    }
    if (types.is_integral(type) && TypeTable::integer_bits(types.kind(type)) < 32) {
        inc.store_conv = ctx_.conversions.steps(TypeTable::kInt, type);  // char, short: computed as int
    }
    inc.target = std::move(target);
    return make(type, e.prefix, range, std::move(inc));
}  // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): owned by the variant

BExprPtr ExpressionBinder::conditional(const ast::ConditionalExpr& c, SourceRange range) {
    const bool wanted = place_.expr != nullptr && place_.expr == current_;
    ConditionalBinder binder(ctx_, range, place_.type, wanted ? *place_.target : std::function<BExprPtr()>());
    auto value = binder.bind(c);
    place_.used = place_.used || (wanted && binder.in_place());
    return value;
}

BExprPtr ExpressionBinder::multidimensional_subscript(const ast::SubscriptExpr& s, BExprPtr base, SourceRange range) {
    // C++23 `obj[i, j]`: the class's operator[] with every index as an argument.
    const TypeTable& types = ctx_.types;
    if (!types.is_record(base->type) ||
        members_.find(types.info(base->type).decl, "operator[]").kind != MemberResult::Kind::Methods) {
        ctx_.report(DiagnosticFactory::not_subscriptable(s.base->range, types.name(base->type)));
        return nullptr;
    }
    std::vector<BExprPtr> args;
    auto first = bind(*s.index);
    if (!first) {
        return nullptr;
    }
    args.push_back(std::move(first));
    for (const auto& extra : s.more) {
        auto bound = bind(*extra);
        if (!bound) {
            return nullptr;
        }
        args.push_back(std::move(bound));
    }
    return call_candidates("operator[]", {}, std::move(args), range, range, std::move(base), true);
}

BExprPtr ExpressionBinder::subscript(const ast::SubscriptExpr& s, SourceRange range) {
    const TypeTable& types = ctx_.types;
    auto base = bind(*s.base);
    if (!base) {
        return nullptr;
    }
    if (!s.more.empty() && ctx_.features.standard_allows(Feature::MultidimensionalSubscript)) {
        return multidimensional_subscript(s, std::move(base), range);
    }
    auto index = bind(*s.index, s.more.empty() ? Use::Value : Use::Statement);
    // Before C++23 `a[i, j]` is a comma expression: only the last index counts.
    for (std::size_t i = 0; i < s.more.size() && index; ++i) {
        auto next = bind(*s.more[i], i + 1 == s.more.size() ? Use::Value : Use::Statement);
        if (!next) {
            return nullptr;
        }
        const TypeRef type = next->type;
        const bool lvalue = next->lvalue;
        index = make(type, lvalue, range, BComma{std::move(index), std::move(next)});
    }
    if (!index) {
        return nullptr;
    }
    if (!types.is_record(base->type)) {
        index = to_rvalue(std::move(index));
    }
    if (types.is_record(base->type)) {
        if (has_operator("operator[]", *base, index.get())) {
            return call_operator("operator[]", std::move(base), std::move(index), range);
        }
        ctx_.report(DiagnosticFactory::not_subscriptable(s.base->range, types.name(base->type)));
        return nullptr;
    }
    if ((!types.is_array(base->type) && !types.is_pointer(base->type)) || types.is_void_pointer(base->type)) {
        ctx_.report(DiagnosticFactory::not_subscriptable(s.base->range, types.name(base->type)));
        return nullptr;
    }
    if (!types.is_integral(index->type)) {
        report_invalid_operands("[]", *base, index.get(), range);
        return nullptr;
    }
    index = ctx_.conversions.convert(std::move(index), TypeTable::kLong);
    BIndex idx;
    TypeRef element = 0;
    bool is_const = false;
    if (types.is_array(base->type) && base->lvalue) {
        element = types.info(base->type).target;
        idx.bound = types.info(base->type).count;
        is_const = base->is_const;
        idx.base = std::move(base);
    } else {
        base = to_rvalue(std::move(base));
        element = types.info(base->type).target;
        is_const = types.info(base->type).target_const;
        idx.base_is_pointer = true;
        idx.base = std::move(base);
    }
    idx.index = std::move(index);
    idx.elem_cells = types.cells(element);
    auto e = make(element, true, range, std::move(idx));
    e->is_const = is_const;
    return e;
}

BExprPtr ExpressionBinder::member(const ast::MemberExpr& m, SourceRange range) {
    const TypeTable& types = ctx_.types;
    auto base = bind(*m.base);
    if (!base) {
        return nullptr;
    }
    if (m.arrow) {
        base = through_arrow(std::move(base), m.base->range);
        if (!base) {
            return nullptr;
        }
        base = to_rvalue(std::move(base));
        if (!types.is_pointer(base->type) || !types.is_record(types.info(base->type).target)) {
            report_invalid_operands("->", *base, nullptr, m.base->range);
            return nullptr;
        }
        const TypeInfo info = types.info(base->type);
        BDeref deref;
        deref.cells = types.cells(info.target);
        deref.pointer = std::move(base);
        base = make(info.target, true, m.base->range, std::move(deref));
        base->is_const = info.target_const;
    }
    if (!types.is_record(base->type)) {
        ctx_.report(DiagnosticFactory::no_member(m.member_range, types.name(base->type), m.member, std::nullopt));
        return nullptr;
    }
    return member_of(std::move(base), m.member, m.member_range, range, false);
}

void ExpressionBinder::check_library_member(TypeRef type, const std::string& member, SourceRange range) {
    if (ctx_.library_depth > 0 || ctx_.templates == nullptr || !ctx_.types.is_record(type)) {
        return;
    }
    std::string_view library_class = ctx_.templates->library_class_name(type);
    if (library_class.empty() && ctx_.types.record(type).library) {
        library_class = ctx_.types.record(type).own_name;
    }
    if (library_class.empty()) {
        return;
    }
    const std::string key = std::string(library_class) + "::" + member;
    if (const auto since = library::standard_of(key); since && ctx_.options.standard < *since) {
        ctx_.report(DiagnosticFactory::library_requires_standard(range, "std::" + key, *since));
    }
}

BExprPtr ExpressionBinder::member_of(BExprPtr object, const std::string& name, SourceRange name_range,
                                     SourceRange range, bool want_methods) {
    TypeTable& types = ctx_.types;
    const std::uint32_t record = types.info(object->type).decl;
    check_library_member(object->type, name, name_range);
    const MemberResult m = members_.find(record, name);
    switch (m.kind) {
        case MemberResult::Kind::None:
            if (const Symbol* member = static_member(record, name)) {
                return static_value(*member, name, range);  // `object.count`
            }
            ctx_.report(DiagnosticFactory::no_member(name_range, types.name(object->type), name,
                                                     NameSuggester::closest(name, members_.names(record))));
            return nullptr;
        case MemberResult::Kind::Ambiguous:
            ctx_.report(DiagnosticFactory::ambiguous_name(name_range, name));
            return nullptr;
        case MemberResult::Kind::Methods:
            if (!want_methods) {
                ctx_.report(DiagnosticFactory::function_not_called(name_range, name, Severity::Error));
            }
            return nullptr;
        case MemberResult::Kind::Field: break;
    }
    if (!may_use(m.access, m.holder)) {
        ctx_.report(DiagnosticFactory::inaccessible_member(name_range, name, types.record_at(m.holder).name,
                                                           m.access == ast::Access::Private ? "private" : "protected"));
        return nullptr;
    }
    auto sub = base_subobject(std::move(object), m.owner);
    const bool is_const = (sub->is_const && !m.field->is_mutable) || m.field->is_const;
    BMember mem;
    mem.base = std::move(sub);
    mem.offset = m.field->offset;
    mem.cells = types.cells(m.field->type);
    auto e = make(m.field->type, true, range, std::move(mem));
    e->is_const = is_const;
    if (m.field->deref) {
        auto target = referred(std::move(e));
        return target;
    }
    return e;
}

BExprPtr ExpressionBinder::through_arrow(BExprPtr base, SourceRange range) {
    // `p->x` on a class (a smart pointer): apply its operator-> until a pointer comes out.
    for (int depth = 0; depth < 8 && base && ctx_.types.is_record(base->type); ++depth) {
        if (!has_operator("operator->", *base, nullptr)) {
            break;
        }
        base = call_operator("operator->", std::move(base), nullptr, range);
    }
    return base;
}

BExprPtr ExpressionBinder::cast(const ast::CastExpr& c, SourceRange range) {
    const TypeTable& types = ctx_.types;
    const auto* const braces = c.kind == ast::CastKind::List ? std::get_if<ast::InitList>(&c.operand->node) : nullptr;
    std::optional<ResolvedType> target;
    if (braces != nullptr && c.type.declarator.parts.empty() && ctx_.templates->lacks_arguments(c.type.spec)) {
        std::vector<const ast::Expr*> elements;  // `std::pair{1, 2.5}`
        elements.reserve(braces->elements.size());
        for (const ast::Expr& element : braces->elements) {
            elements.push_back(&element);
        }
        target = ctx_.declarations->deduce_class(c.type.spec, elements, true);
    } else {
        target = ctx_.type_resolver->resolve(c.type);
    }
    if (!target) {
        return nullptr;
    }
    if (target->is_auto) {
        ctx_.report(DiagnosticFactory::unsupported_type(range, "auto"));
        return nullptr;
    }
    if (c.kind == ast::CastKind::Dynamic) {
        return dynamic_cast_to(target->type, *c.operand, range);
    }
    if (c.kind == ast::CastKind::Const) {
        return const_cast_to(target->type, *c.operand, range);
    }
    if (c.kind == ast::CastKind::List) {
        // `Order{5, 2}`, `Point{1, 2}`, `int{3}`: direct-list-initialization (C++11).
        if (braces == nullptr || !ctx_.features.allow(Feature::InitializerLists, range)) {
            return nullptr;
        }
        if (!types.is_scalar(target->type)) {
            return list_temporary(target->type, *braces, range, true);
        }
        if (braces->elements.size() > 1) {
            ctx_.report(DiagnosticFactory::too_many_initializers(range, 1, braces->elements.size()));
            return nullptr;
        }
        if (braces->elements.empty()) {
            return constant(target->type, 0, range);  // `int{}` value-initializes
        }
        auto value = bind_rvalue(braces->elements.front());
        if (!value) {
            return nullptr;
        }
        if (ctx_.initializers->narrowing(*value, target->type)) {
            ctx_.report(DiagnosticFactory::narrowing(braces->elements.front().range, types.name(value->type),
                                                     types.name(target->type)));
            return nullptr;
        }
        return convert_to(std::move(value), target->type);
    }
    if (types.is_void(target->type)) {
        auto operand = bind(*c.operand, Use::Statement);
        if (!operand) {
            return nullptr;
        }
        if (types.is_void(operand->type)) {
            return operand;
        }
        BComma both;  // its value is thrown away, and there is none after it
        both.lhs = std::move(operand);
        both.rhs = constant(TypeTable::kVoid, 0, range);
        return make(TypeTable::kVoid, false, range, std::move(both));
    }
    if (types.is_reference(target->type)) {
        if (auto object = bind(*c.operand); object && object->lvalue) {
            if (auto seen = cast_to_reference(object, target->type, range)) {
                return seen;
            }
        } else if (!object) {
            return nullptr;
        }
    }
    auto operand = bind_rvalue(*c.operand);
    if (!operand) {
        return nullptr;
    }
    if (types.is_record(target->type)) {
        // `T(x)` to a class: x itself, a conversion operator of x, or a constructor of T.
        if (operand->type == target->type) {
            return operand;
        }
        if (types.is_record(operand->type)) {
            if (auto op = ctx_.overloads->conversion_operator(operand->type, target->type, true)) {
                return call_conversion(std::move(operand), *op);
            }
        }
        std::vector<BExprPtr> args;
        args.push_back(std::move(operand));
        return construct_temporary(target->type, std::move(args), range, true);
    }
    if (types.is_record(operand->type) && !types.is_record(target->type)) {
        if (auto op = ctx_.overloads->conversion_operator(operand->type, target->type, true)) {
            operand = to_rvalue(call_conversion(std::move(operand), *op));
            if (!operand) {
                return nullptr;
            }
        }
    }
    if (types.is_record(target->type) || types.is_record(operand->type) ||
        !ctx_.conversions.can_cast(*operand, target->type)) {
        ctx_.report(DiagnosticFactory::cannot_convert(range, types.name(operand->type), types.name(target->type)));
        return nullptr;
    }
    auto out = ctx_.conversions.cast(std::move(operand), target->type);
    out->range = range;
    return out;
}

BExprPtr ExpressionBinder::cast_to_reference(BExprPtr& object, TypeRef type, SourceRange range) {
    TypeTable& types = ctx_.types;
    const TypeInfo reference = types.info(type);
    const bool is_const = object->is_const || reference.target_const;
    BExprPtr out;
    if (object->type == reference.target) {
        out = std::move(object);
    } else if (!types.is_record(object->type) || !types.is_record(reference.target)) {
        return nullptr;
    } else {
        const std::uint32_t from = types.info(object->type).decl;
        const std::uint32_t to = types.info(reference.target).decl;
        if (ctx_.hierarchy.find_base(from, to)) {
            out = base_subobject(std::move(object), to);
        } else if (const auto path = ctx_.hierarchy.find_base(to, from); path && !path->via_virtual) {
            // From a base to a class derived from it: the same as with pointers.
            const TypeRef address = types.pointer_to(object->type, is_const);
            auto pointer = make(address, false, range, BAddressOf{std::move(object)});
            pointer = ctx_.conversions.cast(std::move(pointer), types.pointer_to(reference.target, is_const));
            out = make(reference.target, true, range, BDeref{std::move(pointer), types.cells(reference.target)});
        } else {
            return nullptr;
        }
    }
    out->range = range;
    out->is_const = is_const;
    out->expiring = types.is_rvalue_reference(type);
    return out;
}

BExprPtr ExpressionBinder::const_cast_to(TypeRef type, const ast::Expr& expr, SourceRange range) {
    const TypeTable& types = ctx_.types;
    const bool reference = types.is_reference(type);
    auto operand = reference ? bind(expr) : bind_rvalue(expr);
    if (!operand) {
        return nullptr;
    }
    const TypeInfo target = types.info(type);
    const bool same_object = reference ? operand->lvalue && operand->type == target.target
                                       : types.is_pointer(type) && types.is_pointer(operand->type) &&
                                             types.info(operand->type).target == target.target;
    if (!same_object) {
        ctx_.report(DiagnosticFactory::cannot_convert(range, types.name(operand->type), types.name(type)));
        return nullptr;
    }
    operand->range = range;
    if (reference) {
        operand->is_const = target.target_const;
        operand->expiring = types.is_rvalue_reference(type);
    } else {
        operand->type = type;
    }
    return operand;
}

BExprPtr ExpressionBinder::dynamic_cast_to(TypeRef type, const ast::Expr& expr, SourceRange range) {
    TypeTable& types = ctx_.types;
    const bool reference = types.is_reference(type);
    auto operand = reference ? bind(expr) : bind_rvalue(expr);
    if (!operand) {
        return nullptr;
    }
    // What is known of the object before running: its class, and if it can be changed.
    const TypeRef from = operand->type;
    const bool points = !reference && types.is_pointer(from) && types.is_pointer(type);
    const TypeRef source = points ? types.info(from).target : from;
    const bool source_const = points ? types.info(from).target_const : operand->is_const;
    const TypeInfo target = types.info(type);
    if (!(points || (reference && operand->lvalue)) || !types.is_record(source) || !types.is_record(target.target) ||
        (source_const && !target.target_const)) {
        ctx_.report(DiagnosticFactory::cannot_convert(range, types.name(from), types.name(type)));
        return nullptr;
    }
    const std::uint32_t wanted = types.info(target.target).decl;
    const std::uint32_t known = types.info(source).decl;
    if (wanted == known || ctx_.hierarchy.find_base(known, wanted)) {  // to a base: nothing to ask
        return reference ? cast_to_reference(operand, type, range) : convert_to(std::move(operand), type);
    }
    if (!types.record_at(known).has_header) {
        ctx_.report(DiagnosticFactory::not_polymorphic(range, types.name(source)));
        return nullptr;
    }
    BConvert dynamic;
    dynamic.conv = Conv::DynamicCast;
    dynamic.record = wanted;
    if (!reference) {
        dynamic.operand = std::move(operand);
        return make(type, false, range, std::move(dynamic));
    }
    dynamic.operand = make(types.pointer_to(source), false, range, BAddressOf{std::move(operand)});
    std::vector<BExprPtr> args;
    args.push_back(make(types.pointer_to(target.target), false, range, std::move(dynamic)));
    const Symbol* const check = ctx_.symbols.lookup_qualified({"std"}, "__cast_result");
    const auto candidates = ctx_.templates->function_candidates(*check, {args.front().get()}, range);
    auto found = call_candidates("__cast_result", candidates, std::move(args), range, range, nullptr, false);
    if (!found) {
        return nullptr;
    }
    auto object = make(target.target, true, range, BDeref{std::move(found), types.cells(target.target)});
    object->is_const = target.target_const;
    return object;
}

std::optional<std::optional<TypeRef>> ExpressionBinder::named_class(const ast::Expr& expr) const {
    if (const auto* id = std::get_if<ast::Identifier>(&expr.node)) {
        const Symbol* const symbol = ctx_.type_resolver->find(*id, id->name, expr.range);
        if (symbol != nullptr && symbol->kind == SymbolKind::Type) {
            ast::TypeDesc desc;
            desc.spec.name = id->name;
            desc.spec.scope = id->scope;
            desc.spec.scope_class = id->scope_class;
            desc.spec.range = expr.range;
            const auto resolved = ctx_.type_resolver->resolve(desc);
            return resolved ? std::optional<TypeRef>(resolved->type) : std::nullopt;
        }
    } else if (const auto* box = std::get_if<ast::CallExpr>(&expr.node); box != nullptr && box->concept_id) {
        if (Symbol* symbol = ctx_.type_resolver->find(*box, box->callee, expr.range)) {
            return ctx_.templates->instantiate_named(symbol, box->template_args, box->callee, box->callee_range);
        }
    }
    return std::nullopt;
}

std::optional<TypeRef> ExpressionBinder::named_member(const ast::TypeDesc& desc) {
    const ast::TypeSpec& spec = desc.spec;
    if (spec.scope.empty() || !spec.template_args.empty() || spec.empty_args || !desc.declarator.parts.empty()) {
        return std::nullopt;
    }
    const Symbol* const scope = ctx_.type_resolver->find_scope(spec.scope, spec.scope_class.get(), spec.range);
    if (scope == nullptr || scope->kind != SymbolKind::Type || !ctx_.types.is_record(scope->type) ||
        members_.find(ctx_.types.info(scope->type).decl, spec.name).kind != MemberResult::Kind::Field) {
        return std::nullopt;
    }
    ast::Identifier id;
    id.name = spec.name;
    id.scope = spec.scope;
    ast::Expr member;
    member.range = spec.range;
    member.node = std::move(id);
    const auto bound = bind_unevaluated(member);
    return bound ? std::optional(bound->type) : std::nullopt;
}

BExprPtr ExpressionBinder::size_of(const ast::SizeofExpr& s, SourceRange range) {
    const TypeTable& types = ctx_.types;
    TypeRef type = 0;
    if (!s.pack.empty()) {  // `sizeof...(x)`, and x is not a pack
        ctx_.report(DiagnosticFactory::nothing_to_expand(range));
        return nullptr;
    }
    if (const auto member = s.type ? named_member(*s.type) : std::nullopt) {  // `sizeof(Point::x)`
        type = *member;
    } else if (s.type) {
        auto resolved = ctx_.type_resolver->resolve(*s.type);
        if (!resolved || resolved->is_auto) {
            return nullptr;
        }
        type = resolved->type;
    } else if (const auto named = named_class(*s.operand)) {  // `sizeof(Point)` reads like `sizeof(point)`
        if (!*named) {
            return nullptr;
        }
        type = **named;
    } else {
        const auto operand = bind_unevaluated(*s.operand);
        if (!operand) {
            return nullptr;
        }
        type = operand->type;
    }
    if (types.is_reference(type)) {
        type = types.info(type).target;
    }
    return constant(TypeTable::kLong, types.byte_size(type), range);
}

BExprPtr ExpressionBinder::bind_unevaluated(const ast::Expr& expr) {
    // Nothing of it is run: the objects that it would make neither are made nor end.
    const std::size_t mark = ctx_.fn != nullptr ? ctx_.fn->temporaries.size() : 0;
    ++ctx_.unevaluated;
    auto bound = bind(expr);
    --ctx_.unevaluated;
    if (ctx_.fn != nullptr) {
        ctx_.statements->drop_temporaries(mark);
    }
    return bound;
}

std::optional<ResolvedType> ExpressionBinder::decltype_of(const ast::Expr& expr) {
    TypeTable& types = ctx_.types;
    const auto bound = bind_unevaluated(expr);
    if (!bound) {
        return std::nullopt;
    }
    ResolvedType out;
    out.type = bound->type;
    const bool names = !expr.parenthesized && (std::holds_alternative<ast::Identifier>(expr.node) ||
                                               std::holds_alternative<ast::MemberExpr>(expr.node));
    if (names) {  // the type that it is declared with
        if (const auto* const variable = std::get_if<BVar>(&bound->node)) {
            if (variable->reference && !variable->copied) {
                out.type = types.reference_to(bound->type, bound->is_const, variable->rvalue_reference);
            } else {
                out.is_const = bound->is_const;
            }
            return out;
        }
        if (const auto* const member = std::get_if<BMember>(&bound->node);
            member != nullptr && types.is_record(member->base->type)) {
            for (const FieldInfo& field : types.record(member->base->type).fields) {
                out.is_const = out.is_const || (field.offset == member->offset && field.is_const);
            }
            return out;
        }
    }
    if (bound->lvalue && !makes_object(*bound)) {  // any other object: a reference to it
        out.type = types.reference_to(bound->type, bound->is_const, bound->expiring);
    }
    return out;
}

bool ExpressionBinder::makes_object(const BExpr& expr) {
    return expr.expiring && (std::holds_alternative<BTemp>(expr.node) || std::holds_alternative<BCall>(expr.node) ||
                             std::holds_alternative<BHostCall>(expr.node) || object_slot(expr));
}

std::optional<std::uint32_t> ExpressionBinder::object_slot(const BExpr& expr) {
    return std::visit(detail::Overloaded{
                          [](const BTemp& t) { return t.init ? std::nullopt : std::optional(t.offset); },
                          [](const BCall& c) { return c.result_temp; },
                          [](const BConditional& c) { return c.result_temp; },
                          [](const auto&) -> std::optional<std::uint32_t> { return std::nullopt; },
                      },
                      expr.node);
}

BExprPtr ExpressionBinder::new_expr(const ast::NewExpr& n, SourceRange range) {
    TypeTable& types = ctx_.types;
    auto resolved = ctx_.type_resolver->resolve(n.type);
    if (!resolved || resolved->is_auto || types.is_void(resolved->type) || types.is_reference(resolved->type)) {
        if (resolved) {
            ctx_.report(DiagnosticFactory::unsupported_type(range, types.name(resolved->type)));
        }
        return nullptr;
    }
    const TypeRef type = resolved->type;
    BNew node;
    node.elem_cells = std::max<std::uint32_t>(1, types.cells(type));
    const std::vector<ast::Expr>& values = n.list ? n.list->elements : n.args;
    if (n.array_size) {
        node.count = bind_converted(*n.array_size, TypeTable::kLong);
        if (!node.count) {
            return nullptr;
        }
        node.zero = n.has_parens;
        if (!values.empty()) {
            ctx_.report(DiagnosticFactory::unsupported_syntax(range, "array new with initializers"));
            return nullptr;
        }
    }
    if (types.is_record(type)) {
        const RecordInfo& info = types.record(type);
        node.record = types.info(type).decl;
        if (info.is_abstract) {
            ctx_.report(DiagnosticFactory::abstract_class(range, info.name, std::nullopt));
            return nullptr;
        }
        if (!values.empty() && n.list &&
            (ctx_.initializers->is_aggregate(type) || ctx_.initializers->initializer_list_constructor(type))) {
            return new_from_list(std::move(node), *n.list, type, resolved->is_const, range);
        }
        std::vector<BExprPtr> args;
        for (const auto& a : values) {
            auto bound = bind(a);
            if (!bound) {
                return nullptr;
            }
            args.push_back(std::move(bound));
        }
        // `new Point(other)` for a class without constructors: a plain copy of the cells.
        if (!info.user_constructors && info.constructors.empty() && args.size() == 1 && !n.array_size &&
            args.front()->type == type) {
            return heap_copy(std::move(node), std::move(args.front()), type, resolved->is_const, range);
        }
        if (info.user_constructors || (!args.empty() && !info.constructors.empty())) {
            std::vector<Callee> ctors;
            ctors.reserve(info.constructors.size());
            for (const std::uint32_t id : info.constructors) {
                ctors.push_back(Callee{false, id});
            }
            for (const Callee& c : ctx_.templates->constructor_candidates(types.info(type).decl, args, range)) {
                ctors.push_back(c);
            }
            if (n.array_size) {
                if (!args.empty()) {
                    ctx_.report(DiagnosticFactory::unsupported_syntax(range, "array new with initializers"));
                    return nullptr;
                }
                std::optional<std::uint32_t> default_ctor;
                for (const std::uint32_t id : info.constructors) {
                    if (ctx_.overloads->defaults(Callee{false, id}) == ctx_.functions[id].params.size()) {
                        default_ctor = id;
                    }
                }
                if (!default_ctor) {
                    ctx_.report(DiagnosticFactory::no_default_constructor(range, info.name));
                    return nullptr;
                }
                const std::uint32_t ctor = *default_ctor;  // NOLINT(bugprone-unchecked-optional-access): checked above
                node.constructor = ctor;
                node.zero = n.has_parens && ctx_.initializers->zeroes_first(ctor);
                if (!ctx_.functions[ctor].params.empty()) {
                    ctx_.report(DiagnosticFactory::unsupported_syntax(range, "default arguments in array new"));
                    return nullptr;
                }
                node.loop_temps = ctx_.allocate_local(3);
                ctx_.bodies->use(ctor, range);
                return make(types.pointer_to(type, resolved->is_const), false, range, std::move(node));
            }
            auto chosen = ctx_.overloads->resolve(info.name, ctors, args, range);
            if (!chosen) {
                return nullptr;
            }
            auto prepared = ctx_.overloads->prepare(*chosen, std::move(args), range);
            if (!prepared) {
                return nullptr;
            }
            node.constructor = chosen->id;
            node.zero = n.has_parens && ctx_.initializers->zeroes_first(chosen->id);
            node.ctor_args = std::move(*prepared);
            ctx_.bodies->use(chosen->id, range);
        } else if (!args.empty()) {
            ctx_.report(DiagnosticFactory::no_matching_function(range, info.name, ctx_.overloads->describe(args)));
            return nullptr;
        } else {
            node.zero = n.has_parens;
            // Members with constructors or default initializers: the implicit
            // default constructor runs on every object.
            const bool has_header = info.has_header;  // binding the constructor may add records
            if (!ctx_.initializers->trivial_default_initialization(type)) {
                node.constructor = ctx_.declarations->implicit_default_constructor(*node.record, range);
            }
            if (n.array_size && (has_header || node.constructor)) {
                node.loop_temps = ctx_.allocate_local(3);  // headers and constructors for every element
            }
        }
    } else if (!values.empty()) {
        if (values.size() != 1) {
            ctx_.report(DiagnosticFactory::too_many_initializers(range, 1, values.size()));
            return nullptr;
        }
        node.scalar_init = bind_converted(values.front(), type);
        if (!node.scalar_init) {
            return nullptr;
        }
    } else {
        node.zero = n.has_parens;
    }
    return make(types.pointer_to(type, resolved->is_const), false, range, std::move(node));
}

BExprPtr ExpressionBinder::lambda(const ast::LambdaExpr& l, SourceRange range) {
    if (ctx_.fn == nullptr) {  // lambdas are bound inside a function (the script, at least)
        return nullptr;
    }
    TypeTable& types = ctx_.types;
    std::vector<DeclarationBinder::Capture> captures;
    std::vector<BExprPtr> sources;  // what each capture is initialized from
    // `[this]`, `[*this]` (C++17), or a default capture in a member function:
    // the closure holds the object's address (__this) or a copy of it (__self),
    // through which the body reaches `this` and the members.
    const bool in_member = ctx_.fn != nullptr && ctx_.fn->record && ctx_.fn->has_this;
    if (l.copies_this || l.captures_this || (l.default_capture != 0 && in_member)) {
        if (l.copies_this && !ctx_.features.allow(Feature::LambdaCopiesThis, range)) {
            return nullptr;
        }
        auto outer = captured_this(range);
        auto pointer = outer ? std::move(outer) : this_pointer(range);
        if (!pointer) {
            return nullptr;
        }
        const TypeInfo target = types.info(pointer->type);
        if (l.copies_this) {
            BDeref deref;
            deref.cells = types.cells(target.target);
            deref.pointer = std::move(pointer);
            auto object = make(target.target, true, range, std::move(deref));
            object->is_const = target.target_const;
            captures.push_back(DeclarationBinder::Capture{"__self", false, target.target, false});
            sources.push_back(std::move(object));
        } else {
            const TypeRef type = pointer->type;
            captures.push_back(DeclarationBinder::Capture{"__this", false, type, false});
            sources.push_back(std::move(pointer));
        }
    }
    std::set<std::string> taken;
    for (const auto& p : l.function->params) {
        taken.insert(p.declarator.name);
    }
    auto capture_variable = [&](const std::string& name, bool by_reference, SourceRange at, bool explicit_capture) {
        // Script mode: top-level variables are globals, and naming one in the
        // capture list copies it like a local (C++ would reject the capture).
        Symbol* symbol = explicit_capture ? ctx_.symbols.lookup(name) : ctx_.symbols.lookup_local(name);
        if (symbol == nullptr || symbol->kind != SymbolKind::Variable) {
            if (explicit_capture) {
                ctx_.report(DiagnosticFactory::unknown_identifier(at, name, std::nullopt));
                return false;
            }
            return true;  // globals and functions are used directly
        }
        captures.push_back(DeclarationBinder::Capture{name, by_reference, symbol->type, symbol->is_const});
        sources.push_back(variable(*symbol, name, at));
        taken.insert(name);
        return true;
    };
    for (const auto& c : l.captures) {
        if (c.init) {
            auto value = bind(*c.init);
            if (!value) {
                return nullptr;
            }
            if (!c.by_reference && !types.is_record(value->type)) {
                value = to_rvalue(std::move(value));
            }
            if (c.by_reference && !value->lvalue) {
                ctx_.report(DiagnosticFactory::reference_needs_lvalue(c.range, types.name(value->type)));
                return nullptr;
            }
            captures.push_back(DeclarationBinder::Capture{c.name, c.by_reference, value->type, value->is_const});
            sources.push_back(std::move(value));
            taken.insert(c.name);
            continue;
        }
        if (!capture_variable(c.name, c.by_reference, c.range, true)) {
            return nullptr;
        }
    }
    if (l.default_capture != 0 && l.function->body) {
        for (const std::string& name : CaptureAnalysis::names(*l.function->body)) {
            if (taken.find(name) == taken.end()) {
                (void)capture_variable(name, l.default_capture == '&', range, false);
            }
        }
    }

    std::optional<TypeRef> closure;
    if (const auto known = ctx_.fn->deduced_lambdas.extract(&l)) {
        closure = known.mapped();
    } else {
        closure = ctx_.declarations->bind_lambda(l, captures, range);
    }
    if (!closure) {
        return nullptr;
    }
    if (ctx_.fn->deducing) {
        ctx_.fn->deduced_lambdas.emplace(&l, *closure);
    }
    // The lambda expression is a temporary closure object holding the captures.
    BTemp temp;
    temp.cells = types.cells(*closure);
    temp.offset = ctx_.allocate_local(temp.cells);
    BVar slot;
    slot.offset = temp.offset;
    slot.cells = temp.cells;
    const RecordInfo& info = types.record(*closure);
    for (std::size_t i = 0; i < captures.size(); ++i) {
        const FieldInfo& field = info.fields[i];
        BMember m;
        m.base = make(*closure, true, range, slot);
        m.offset = field.offset;
        m.cells = types.cells(field.type);
        auto target = make(field.type, true, range, std::move(m));
        if (captures[i].by_reference) {
            const TypeRef pointer = field.type;
            BStmt store;
            store.range = range;
            store.node = BStore{std::move(target), make(pointer, false, range, BAddressOf{std::move(sources[i])})};
            temp.init_stmts.push_back(std::move(store));
        } else if (!ctx_.initializers->initialize_from(std::move(target), field.type, std::move(sources[i]),
                                                       temp.init_stmts)) {
            return nullptr;
        }
    }
    if (ctx_.initializers->needs_destruction(*closure)) {
        ctx_.fn->temporaries.push_back(FunctionContext::Temporary{temp.offset, *closure, {}});
        temp.init_stmts.push_back(ready(temp.offset, range));
    }
    auto e = make(*closure, true, range, std::move(temp));
    e->expiring = true;
    return e;
}

BExprPtr ExpressionBinder::allocate(TypeRef type, BExprPtr count, SourceRange range) {
    TypeTable& types = ctx_.types;
    if (!count) {
        return nullptr;
    }
    auto n = convert_to(to_rvalue(std::move(count)), TypeTable::kLong);
    if (!n) {
        return nullptr;
    }
    BNew node;  // no constructor, no headers: __cppi_construct builds each element
    node.elem_cells = std::max<std::uint32_t>(1, types.cells(type));
    node.count = std::move(n);
    return make(types.pointer_to(type), false, range, std::move(node));
}

BExprPtr ExpressionBinder::deallocate(BExprPtr pointer, SourceRange range) {
    const TypeTable& types = ctx_.types;
    if (!pointer) {
        return nullptr;
    }
    pointer = to_rvalue(std::move(pointer));
    if (!types.is_pointer(pointer->type)) {
        report_invalid_operands("__cppi_deallocate", *pointer, nullptr, range);
        return nullptr;
    }
    BDelete node;  // no destructor: __cppi_destroy ran it on each element still alive
    node.array = true;
    node.elem_cells = std::max<std::uint32_t>(1, types.cells(types.info(pointer->type).target));
    node.pointer = std::move(pointer);
    return make(TypeTable::kVoid, false, range, std::move(node));
}

BExprPtr ExpressionBinder::start_thread(const ast::CallExpr& c, SourceRange range) {
    BIntrinsic node;
    node.which = static_cast<std::uint8_t>(Intrinsic::ThreadStart);
    for (const ast::Expr& arg : c.args) {  // the function and the pointer that it takes
        auto value = bind_rvalue(arg);
        if (!value) {
            return nullptr;
        }
        if (!ctx_.types.is_pointer(value->type)) {
            report_invalid_operands("__cppi_thread_start", *value, nullptr, range);
            return nullptr;
        }
        node.args.push_back(std::move(value));
    }
    return make(TypeTable::kLong, false, range, std::move(node));
}

BExprPtr ExpressionBinder::delete_expr(const ast::DeleteExpr& d, SourceRange range) {
    TypeTable& types = ctx_.types;
    auto pointer = bind_rvalue(*d.operand);
    if (!pointer) {
        return nullptr;
    }
    if (!types.is_pointer(pointer->type) || types.is_void_pointer(pointer->type)) {
        report_invalid_operands(d.array ? "delete[]" : "delete", *pointer, nullptr, range);
        return nullptr;
    }
    const TypeRef target = types.info(pointer->type).target;
    BDelete node;
    node.array = d.array;
    node.elem_cells = std::max<std::uint32_t>(1, types.cells(target));
    if (types.is_record(target)) {
        const RecordInfo& info = types.record(target);
        node.destructor = info.destructor;
        if (info.destructor) {
            node.virtual_destructor = ctx_.functions[*info.destructor].is_virtual && !d.array;
            if (d.array) {
                node.loop_temps = ctx_.allocate_local(2);
            }
        }
    }
    if (node.destructor) {
        ctx_.bodies->use(*node.destructor, range);
    }
    node.pointer = std::move(pointer);
    return make(TypeTable::kVoid, false, range, std::move(node));
}

}  // namespace cppi::sema
