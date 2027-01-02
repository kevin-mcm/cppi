/// @file InitializerBinder.cpp
/// @brief Implementation of InitializerBinder.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/InitializerBinder.hpp"

#include "sema/ExpressionBinder.hpp"
#include "sema/InsideClass.hpp"
#include "sema/LvalueCloner.hpp"
#include "sema/Nesting.hpp"
#include "sema/OverloadResolver.hpp"
#include "sema/StatementBinder.hpp"
#include "sema/TemplateEngine.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/NameSuggester.hpp"
#include "support/Overloaded.hpp"
#include "support/Trial.hpp"

#include <algorithm>
#include <map>
#include <utility>
#include <variant>

namespace cppi::sema {

using detail::DiagnosticFactory;
using detail::NameSuggester;

namespace {

bool is_copy_constructor(const AnalysisContext& ctx, std::uint32_t function, TypeRef record) {
    const FunctionInfo& fn = ctx.functions[function];
    if (fn.params.size() != 1 || !ctx.types.is_reference(fn.params.front().type)) {
        return false;
    }
    return ctx.types.info(fn.params.front().type).target == record;
}

}  // namespace

BExprPtr InitializerBinder::element(const BExpr& array, std::uint32_t index) const {
    const TypeInfo info = ctx_.types.info(array.type);
    BIndex idx;
    idx.base = LvalueCloner::clone(array);
    idx.index = ExpressionBinder::constant(TypeTable::kLong, index, array.range);
    idx.elem_cells = ctx_.types.cells(info.target);
    idx.bound = info.count;
    auto e = ExpressionBinder::make(info.target, true, array.range, std::move(idx));
    e->is_const = array.is_const;
    return e;
}

BExprPtr InitializerBinder::field_of(const BExpr& record, const FieldInfo& field) const {
    BMember m;
    m.base = LvalueCloner::clone(record);
    m.offset = field.offset;
    m.cells = ctx_.types.cells(field.type);
    return ExpressionBinder::make(field.type, true, record.range, std::move(m));
}

BExprPtr InitializerBinder::base_of(const BExpr& record, const BaseInfo& base) const {
    return ctx_.expressions->base_subobject(LvalueCloner::clone(record), base.record);
}

// =============================================================================

bool InitializerBinder::initialize(BExprPtr target, TypeRef type, const ast::VarDeclarator& var, bool fresh_local,
                                   std::vector<BStmt>& out) {
    switch (var.style) {
        case ast::InitStyle::None: return default_initialize(std::move(target), type, fresh_local, var.range, out);
        case ast::InitStyle::Copy:
        case ast::InitStyle::List:
            if (const auto* list = std::get_if<ast::InitList>(&var.init->node)) {
                if (fresh_local && ctx_.types.cells(type) > 0) {
                    out.push_back(stmt(var.range, BUninit{LvalueCloner::clone(*target), ctx_.types.cells(type)}));
                }
                return initialize_list(std::move(target), type, *list, var.init->range, out);
            }
            return initialize_expr(std::move(target), type, *var.init, out);
        case ast::InitStyle::Direct: {
            if (ctx_.types.is_record(type)) {
                std::vector<BExprPtr> args;
                for (const auto& a : var.args) {
                    auto bound = ctx_.expressions->bind(a);
                    if (!bound) {
                        return false;
                    }
                    args.push_back(std::move(bound));
                }
                if (fresh_local) {
                    out.push_back(stmt(var.range, BUninit{LvalueCloner::clone(*target), ctx_.types.cells(type)}));
                }
                return construct(std::move(target), type, std::move(args), var.range, out);
            }
            if (var.args.size() != 1) {
                ctx_.report(DiagnosticFactory::too_many_initializers(var.range, 1, var.args.size()));
                return false;
            }
            return initialize_expr(std::move(target), type, var.args.front(), out);
        }
    }
    return false;
}

bool InitializerBinder::initialize_expr(BExprPtr target, TypeRef type, const ast::Expr& init, std::vector<BStmt>& out) {
    // `int (*p)(int) = f;` with an overloaded `f`: the overload whose type is the pointer's.
    if (ctx_.types.is_function_pointer(type)) {
        const ast::Expr* name = &init;
        if (const auto* u = std::get_if<ast::UnaryExpr>(&init.node); u != nullptr && u->op == ast::UnaryOp::AddressOf) {
            name = u->operand.get();
        }
        if (const auto* id = std::get_if<ast::Identifier>(&name->node); id != nullptr && id->scope.empty()) {
            const Symbol* symbol = ctx_.symbols.lookup(id->name);
            if (symbol != nullptr && symbol->kind == SymbolKind::Functions && symbol->functions.size() > 1) {
                const auto& wanted = ctx_.types.signature(ctx_.types.info(type).target);
                for (const Callee& c : symbol->functions) {
                    if (c.host || c.intrinsic || ctx_.functions[c.id].record ||
                        ctx_.functions[c.id].return_type != wanted.first ||
                        ctx_.functions[c.id].params.size() != wanted.second.size()) {
                        continue;
                    }
                    bool same = true;
                    for (std::size_t i = 0; i < wanted.second.size(); ++i) {
                        same = same && ctx_.functions[c.id].params[i].type == wanted.second[i];
                    }
                    if (same) {
                        return initialize_from(std::move(target), type,
                                               ctx_.expressions->function_pointer(c.id, init.range), out);
                    }
                }
            }
        }
    }
    if (ctx_.types.is_array(type)) {
        if (std::holds_alternative<ast::StringLiteral>(init.node) &&
            ctx_.types.kind(ctx_.types.info(type).target) == TypeKind::Char) {
            const auto& text = std::get<ast::StringLiteral>(init.node).value;
            const TypeInfo info = ctx_.types.info(type);
            if (text.size() + 1 > info.count) {
                ctx_.report(DiagnosticFactory::too_many_initializers(init.range, info.count, text.size() + 1));
                return false;
            }
            out.push_back(stmt(init.range, BZero{LvalueCloner::clone(*target), info.count}));
            for (std::uint32_t i = 0; i < text.size(); ++i) {
                out.push_back(stmt(
                    init.range,
                    BStore{element(*target, i), ExpressionBinder::constant(
                                                    TypeTable::kChar, static_cast<signed char>(text[i]), init.range)}));
            }
            return true;
        }
        auto value = ctx_.expressions->bind(init);
        if (value) {
            ctx_.report(
                DiagnosticFactory::cannot_convert(init.range, ctx_.types.name(value->type), ctx_.types.name(type)));
        }
        return false;
    }
    auto value = ctx_.expressions->bind(init);
    if (!value) {
        return false;
    }
    return initialize_from(std::move(target), type, std::move(value), out);
}  // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): owned by the variant

bool InitializerBinder::initialize_from(BExprPtr target, TypeRef type, BExprPtr value, std::vector<BStmt>& out) {
    const TypeTable& types = ctx_.types;
    const SourceRange range = value->range;
    if (types.is_record(type)) {
        std::vector<BExprPtr> args;
        args.push_back(std::move(value));
        return construct(std::move(target), type, std::move(args), range, out, Written::Copy);
    }
    auto converted = ctx_.expressions->convert_to(ctx_.expressions->to_rvalue(std::move(value)), type);
    if (!converted) {
        return false;
    }
    out.push_back(stmt(range, BStore{std::move(target), std::move(converted)}));
    return true;
}

namespace {

/// Width in bits and signedness of an integer kind (bool is one unsigned bit).
std::optional<std::pair<int, bool>> integer_shape(TypeKind kind) {
    switch (kind) {
        case TypeKind::Bool: return std::pair{1, false};
        case TypeKind::Char: return std::pair{8, true};
        case TypeKind::UChar: return std::pair{8, false};
        case TypeKind::Short: return std::pair{16, true};
        case TypeKind::UShort: return std::pair{16, false};
        case TypeKind::Int: return std::pair{32, true};
        case TypeKind::UInt: return std::pair{32, false};
        case TypeKind::Long: return std::pair{64, true};
        case TypeKind::ULong: return std::pair{64, false};
        default: return std::nullopt;
    }
}

}  // namespace

bool InitializerBinder::narrowing(const BExpr& from, TypeRef to) const {
    const TypeTable& types = ctx_.types;
    if (!ctx_.features.standard_allows(Feature::InitializerLists)) {
        return false;  // C++98 allows it
    }
    const TypeKind source = types.kind(from.type);
    const TypeKind target = types.kind(to);
    const bool source_floating = source == TypeKind::Double;
    const bool target_floating = target == TypeKind::Double;
    const auto* constant = std::get_if<BConst>(&from.node);
    if (source_floating) {
        return !target_floating && integer_shape(target).has_value();  // double -> float: one kind here
    }
    const auto from_shape = integer_shape(source);
    if (!from_shape) {
        return false;  // enums, pointers, classes: not arithmetic narrowing
    }
    if (target_floating) {
        return constant == nullptr;  // an integer constant is assumed to fit a double
    }
    const auto to_shape = integer_shape(target);
    if (!to_shape) {
        return false;
    }
    const auto [from_bits, from_signed] = *from_shape;
    const auto [to_bits, to_signed] = *to_shape;
    const bool always_fits =
        (to_bits > from_bits && (to_signed || !from_signed)) || (to_bits == from_bits && to_signed == from_signed);
    if (always_fits) {
        return false;
    }
    if (constant == nullptr) {
        return true;
    }
    const std::int64_t value = constant->bits;
    if (to_bits >= 64) {
        return to_signed ? (!from_signed && value < 0) : value < 0;
    }
    const std::int64_t low = to_signed ? -(std::int64_t{1} << (to_bits - 1)) : 0;
    const std::int64_t high = to_signed ? (std::int64_t{1} << (to_bits - 1)) - 1 : (std::int64_t{1} << to_bits) - 1;
    return value < low || value > high;
}

bool InitializerBinder::initialize_element(BExprPtr target, TypeRef type, const ast::Expr& item,
                                           std::vector<BStmt>& out, BExprPtr bound) {
    if (!ctx_.types.is_scalar(type) || !ctx_.features.standard_allows(Feature::InitializerLists)) {
        return bound == nullptr ? initialize_expr(std::move(target), type, item, out)
                                : initialize_from(std::move(target), type, std::move(bound), out);
    }
    auto value = bound != nullptr ? ctx_.expressions->to_rvalue(std::move(bound)) : ctx_.expressions->bind_rvalue(item);
    if (!value) {
        return false;
    }
    if (narrowing(*value, type)) {
        ctx_.report(DiagnosticFactory::narrowing(item.range, ctx_.types.name(value->type), ctx_.types.name(type)));
        return false;
    }
    return initialize_from(std::move(target), type, std::move(value), out);
}

std::optional<TypeRef> InitializerBinder::initializer_list_element(TypeRef type) const {
    if (!ctx_.types.is_record(type) || ctx_.templates == nullptr) {
        return std::nullopt;
    }
    const auto origin = ctx_.templates->origin(type);
    if (!origin || origin->second.size() != 1 ||
        !ctx_.templates->is_library_template(origin->first, "initializer_list")) {
        return std::nullopt;
    }
    return ctx_.types.plain(origin->second.front());
}

std::optional<TypeRef> InitializerBinder::initializer_list_constructor(TypeRef type) const {
    const TypeTable& types = ctx_.types;
    if (!types.is_record(type)) {
        return std::nullopt;
    }
    for (const std::uint32_t id : types.record(type).constructors) {
        const auto& params = ctx_.functions[id].params;
        if (params.empty()) {
            continue;
        }
        const TypeRef first =
            types.is_reference(params.front().type) ? types.info(params.front().type).target : params.front().type;
        const bool rest_defaulted = std::all_of(params.begin() + 1, params.end(),
                                                [](const ParamInfo& p) { return p.default_value != nullptr; });
        if (rest_defaulted && initializer_list_element(first)) {
            return first;
        }
    }
    return std::nullopt;
}

bool InitializerBinder::elements_convert(const ast::InitList& list, TypeRef element) const {
    std::size_t accepted = std::variant_npos;  // the kind of literal of the last one that was tried
    for (const ast::Expr& item : list.elements) {
        if (const auto* const inner = std::get_if<ast::InitList>(&item.node)) {
            if (ctx_.overloads->braced_rank(*inner, element) == ConversionRank::None) {
                return false;
            }
            continue;
        }
        if (item.node.index() == accepted) {
            continue;
        }
        const std::size_t mark = ctx_.fn->temporaries.size();
        const bool deducing = std::exchange(ctx_.fn->deducing, true);
        BExprPtr bound;
        {
            const detail::Trial trial(ctx_.sink);  // only its type matters now: it is bound again as an element
            bound = ctx_.expressions->bind(item);
        }
        ctx_.fn->deducing = deducing;
        ctx_.statements->drop_temporaries(mark);
        if (!bound) {
            return true;  // as an element, it will say what is wrong
        }
        if (ctx_.overloads->rank(*bound, element) == ConversionRank::None) {
            return false;
        }
        if (std::holds_alternative<ast::IntLiteral>(item.node) ||
            std::holds_alternative<ast::FloatLiteral>(item.node) ||
            std::holds_alternative<ast::CharLiteral>(item.node) ||
            std::holds_alternative<ast::StringLiteral>(item.node)) {
            accepted = item.node.index();
        }
    }
    return true;
}

bool InitializerBinder::initialize_initializer_list(BExprPtr target, TypeRef type, TypeRef element_type,
                                                    const ast::InitList& list, SourceRange range,
                                                    std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    const auto count = static_cast<std::uint32_t>(list.elements.size());
    const auto fields = types.record(type).fields;  // copy: binding may add types
    const auto find = [&](std::string_view name) {
        return std::find_if(fields.begin(), fields.end(), [&](const FieldInfo& f) { return f.name == name; });
    };
    const auto first = find("__first");
    const auto size = find("__size");
    if (first == fields.end() || size == fields.end()) {
        ctx_.report(DiagnosticFactory::cannot_convert(range, "{...}", types.name(type)));
        return false;
    }
    // The elements live in a temporary array, as in real C++ (destroyed at the
    // end of the full-expression); the list points at it.
    BExprPtr address;
    if (count == 0) {
        address = ExpressionBinder::constant(first->type, 0, range);
    } else {
        const TypeRef array = types.array_of(element_type, count);
        BVar slot;
        slot.cells = std::max<std::uint32_t>(1, types.cells(array));
        slot.offset = ctx_.allocate_local(slot.cells);
        auto elements = ExpressionBinder::make(array, true, range, slot);
        if (!initialize_list(LvalueCloner::clone(*elements), array, list, range, out)) {
            return false;
        }
        if (needs_destruction(array)) {
            ctx_.fn->temporaries.push_back(FunctionContext::Temporary{slot.offset, array, {}});
            out.push_back(stmt(range, BReady{slot.offset}));
        }
        address = ExpressionBinder::make(first->type, false, range, BAddressOf{element(*elements, 0)});
    }
    out.push_back(stmt(range, BStore{field_of(*target, *first), std::move(address)}));
    out.push_back(stmt(range, BStore{field_of(*target, *size), ExpressionBinder::constant(size->type, count, range)}));
    return true;
}  // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): owned by the variant

bool InitializerBinder::designate(TypeRef type, const ast::InitList& list, std::vector<const ast::Expr*>& given) {
    // C++20: `{.x = 5, .y = 2}` names the members in declaration order, each
    // once, and every element has a designator or none does.
    TypeTable& types = ctx_.types;
    if (!ctx_.features.allow(Feature::DesignatedInitializers, list.elements.front().range)) {
        return false;
    }
    const auto& fields = types.record(type).fields;
    std::size_t next = 0;  // fields before this one can no longer be named
    for (std::size_t i = 0; i < list.elements.size(); ++i) {
        const std::string& name = list.designators[i];
        const SourceRange at = list.elements[i].range;
        if (name.empty()) {
            ctx_.report(DiagnosticFactory::designator_order(at, next < fields.size() ? fields[next].name : ""));
            return false;
        }
        const auto field =
            std::find_if(fields.begin(), fields.end(), [&](const FieldInfo& f) { return f.name == name; });
        if (field == fields.end()) {
            std::vector<std::string> names;
            names.reserve(fields.size());
            for (const auto& f : fields) {
                names.push_back(f.name);
            }
            ctx_.report(DiagnosticFactory::no_member(at, types.name(type), name, NameSuggester::closest(name, names)));
            return false;
        }
        const auto index = static_cast<std::size_t>(field - fields.begin());
        if (index < next) {
            ctx_.report(DiagnosticFactory::designator_order(at, name));
            return false;
        }
        given[index] = &list.elements[i];
        next = index + 1;
    }
    return true;
}

bool InitializerBinder::is_aggregate(TypeRef type) const {
    if (!ctx_.types.is_record(type)) {
        return false;
    }
    const RecordInfo& info = ctx_.types.record(type);
    const bool has_plain_bases = std::ranges::all_of(
        info.bases, [](const BaseInfo& base) { return !base.is_virtual && base.access == ast::Access::Public; });
    return !info.user_constructors && !info.has_header &&
           (info.bases.empty() || (has_plain_bases && ctx_.options.standard >= Standard::Cpp17));
}

namespace {

/// True if `{item}` can copy an object, so its type has to be known: the others cannot be one.
bool can_be_object(const ast::Expr& item) {
    return std::visit(detail::Overloaded{
                          [](const ast::InitList&) { return false; },
                          [](const ast::LambdaExpr&) { return false; },
                          [](const ast::StringLiteral&) { return false; },
                          [](const ast::IntLiteral&) { return false; },
                          [](const ast::UnaryExpr& u) { return u.op != ast::UnaryOp::AddressOf; },
                          [](const auto&) { return true; },
                      },
                      item.node);
}

}  // namespace

bool InitializerBinder::initialize_list(BExprPtr target, TypeRef type, const ast::InitList& list, SourceRange range,
                                        std::vector<BStmt>& out, BExprPtr first) {
    TypeTable& types = ctx_.types;
    const auto& items = list.elements;

    // Designated initializers only name the members of an aggregate.
    if (!list.designators.empty() && !is_aggregate(type)) {
        ctx_.report(DiagnosticFactory::cannot_convert(range, "{.member = ...}", types.name(type)));
        return false;
    }

    // `std::initializer_list<int> l = {1, 2};`, or a parameter or temporary of that type (C++11).
    if (const auto element = initializer_list_element(type)) {
        if (!ctx_.features.allow(Feature::InitializerLists, range)) {
            return false;
        }
        return initialize_initializer_list(std::move(target), type, *element, list, range, out);
    }

    if (types.is_scalar(type)) {
        if (items.empty()) {
            out.push_back(stmt(range, BZero{std::move(target), 1}));
            return true;
        }
        if (items.size() > 1) {
            ctx_.report(DiagnosticFactory::too_many_initializers(range, 1, items.size()));
            return false;
        }
        return initialize_element(std::move(target), type, items.front(), out);
    }

    if (types.is_array(type)) {
        const TypeInfo info = types.info(type);
        if (items.size() > info.count) {
            ctx_.report(DiagnosticFactory::too_many_initializers(range, info.count, items.size()));
            return false;
        }
        const TypeRef elem = info.target;
        const bool plain = types.plain_init(elem);
        if (items.size() < info.count && plain) {
            out.push_back(stmt(range, BZero{LvalueCloner::clone(*target), types.cells(type)}));
        }
        for (std::uint32_t i = 0; i < info.count; ++i) {
            auto slot = element(*target, i);
            if (i >= items.size()) {
                // [dcl.init.aggr]: the elements left are initialized as if by `= {}`.
                if (!plain && !initialize_list(std::move(slot), elem, ast::InitList{}, range, out)) {
                    return false;
                }
                continue;
            }
            const ast::Expr& item = items[i];
            bool ok = false;
            if (const auto* sub = std::get_if<ast::InitList>(&item.node)) {
                ok = initialize_list(std::move(slot), elem, *sub, item.range, out);
            } else {
                ok = initialize_element(std::move(slot), elem, item, out, i == 0 ? std::move(first) : nullptr);
            }
            if (!ok) {
                return false;
            }
        }
        return true;
    }

    if (types.is_record(type)) {
        // [dcl.init.list]: an initializer-list constructor wins (`std::vector<int> v = {1, 2};`),
        // except that empty braces value-initialize a class with a default constructor.
        if (const auto list_type = initializer_list_constructor(type)) {
            bool has_default = false;
            for (const std::uint32_t id : types.record(type).constructors) {
                has_default =
                    has_default || ctx_.overloads->defaults(Callee{false, id}) == ctx_.functions[id].params.size();
            }
            const auto element = initializer_list_element(*list_type);
            if (items.empty() ? !has_default : !element || elements_convert(list, *element)) {
                auto object = ctx_.expressions->list_temporary(*list_type, list, range);
                if (!object) {
                    return false;
                }
                std::vector<BExprPtr> args;
                args.push_back(std::move(object));
                return construct(std::move(target), type, std::move(args), range, out);
            }
        }
        if (!is_aggregate(type)) {
            // A class: the braces hold constructor arguments (C++11).
            std::vector<BExprPtr> args;
            for (const auto& item : items) {
                auto bound = ctx_.expressions->bind(item);
                if (!bound) {
                    return false;
                }
                args.push_back(std::move(bound));
            }
            return construct(std::move(target), type, std::move(args), range, out);
        }
        // `Point b{a};` copies `a` (C++11).
        if (first == nullptr && items.size() == 1 && list.designators.empty() && can_be_object(items.front()) &&
            ctx_.features.standard_allows(Feature::InitializerLists)) {
            first = ctx_.expressions->bind(items.front());
            if (!first) {
                return false;
            }
            const bool copies =
                first->type == type ||
                (types.is_record(first->type) &&
                 ctx_.hierarchy.find_base(types.info(first->type).decl, types.info(type).decl).has_value());
            if (copies) {
                return initialize_from(std::move(target), type, std::move(first), out);
            }
        }
        return initialize_members(*target, type, list, range, out, std::move(first));
    }
    ctx_.report(DiagnosticFactory::cannot_convert(range, "{...}", types.name(type)));
    return false;
}

bool InitializerBinder::initialize_members(const BExpr& target, TypeRef type, const ast::InitList& list,
                                           SourceRange range, std::vector<BStmt>& out, BExprPtr first) {
    const TypeTable& types = ctx_.types;
    const auto& items = list.elements;
    const auto bases = types.record(type).bases;  // copies: binding may add types
    const auto fields = types.record(type).fields;
    // Brace elision: `std::array<int, 3> a = {1, 2, 3};` initializes the
    // aggregate's only member, an array, from the whole list.
    if (list.designators.empty() && bases.empty() && fields.size() == 1 && types.is_array(fields.front().type) &&
        (items.size() != 1 || !std::holds_alternative<ast::InitList>(items.front().node))) {
        return initialize_list(field_of(target, fields.front()), fields.front().type, list, range, out,
                               std::move(first));
    }
    // One initializer per base and field, in order, or by designator.
    if (items.size() > bases.size() + fields.size()) {
        ctx_.report(DiagnosticFactory::too_many_initializers(range, bases.size() + fields.size(), items.size()));
        return false;
    }
    std::vector<const ast::Expr*> given(fields.size(), nullptr);
    const std::size_t for_bases = list.designators.empty() ? std::min(bases.size(), items.size()) : 0;
    if (list.designators.empty()) {
        for (std::size_t i = for_bases; i < items.size(); ++i) {
            given[i - for_bases] = &items[i];
        }
    } else if (!designate(type, list, given)) {
        return false;
    }
    if (for_bases < bases.size() || std::ranges::count(given, nullptr) > 0) {
        out.push_back(stmt(range, BZero{LvalueCloner::clone(target), types.cells(type)}));
    }
    const auto initialize_with = [&](BExprPtr slot, TypeRef slot_type, const ast::Expr& item) {
        if (const auto* sub = std::get_if<ast::InitList>(&item.node)) {
            return initialize_list(std::move(slot), slot_type, *sub, item.range, out);
        }
        return initialize_element(std::move(slot), slot_type, item, out,
                                  &item == &items.front() ? std::move(first) : nullptr);
    };
    for (std::size_t i = 0; i < bases.size(); ++i) {
        auto slot = base_of(target, bases[i]);
        if (i < for_bases ? !initialize_with(std::move(slot), bases[i].type, items[i])
                          : !initialize_list(std::move(slot), bases[i].type, ast::InitList{}, range, out)) {
            return false;
        }
    }
    for (std::size_t i = 0; i < fields.size(); ++i) {
        const FieldInfo& field = fields[i];
        auto slot = field_of(target, field);
        bool ok = true;
        if (field.reference && (given[i] != nullptr || field.default_init == nullptr)) {
            ok = bind_reference_member(std::move(slot), field, given[i], range, out);
        } else if (given[i] != nullptr) {
            ok = initialize_with(std::move(slot), field.type, *given[i]);
        } else if (field.default_init != nullptr) {
            ok = initialize_default(std::move(slot), target, field, out);
        } else if (types.is_record(field.type)) {
            ok = default_initialize(std::move(slot), field.type, false, range, out);
        }
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool InitializerBinder::zeroes_first(std::uint32_t constructor) const {
    const FunctionInfo& fn = ctx_.functions[constructor];
    return fn.params.empty() && fn.decl != nullptr && fn.decl->is_defaulted;
}

bool InitializerBinder::construct(BExprPtr target, TypeRef type, std::vector<BExprPtr> args, SourceRange range,
                                  std::vector<BStmt>& out, Written how) {
    TypeTable& types = ctx_.types;
    if (!types.is_record(type)) {
        if (args.empty()) {
            out.push_back(stmt(range, BZero{std::move(target), std::max<std::uint32_t>(1, types.cells(type))}));
            return true;
        }
        if (args.size() > 1) {
            ctx_.report(DiagnosticFactory::too_many_initializers(range, 1, args.size()));
            return false;
        }
        auto value = ctx_.expressions->convert_to(ctx_.expressions->to_rvalue(std::move(args.front())), type);
        if (!value) {
            return false;
        }
        out.push_back(stmt(range, BStore{std::move(target), std::move(value)}));
        return true;
    }
    const std::uint32_t record = types.info(type).decl;
    const RecordInfo& info = types.record_at(record);
    if (info.is_abstract) {
        std::optional<std::string> pure;
        for (const auto& sub : info.subobjects) {
            for (const auto& slot : sub.slots) {
                if (slot.is_pure && !pure) {
                    pure = slot.name;
                }
            }
        }
        ctx_.report(DiagnosticFactory::abstract_class(range, info.name, pure));
        return false;
    }

    if (args.size() == 1) {
        args.front() = ctx_.expressions->convert_object(std::move(args.front()), type);
        if (!args.front()) {
            return false;
        }
    }
    // Copying from an object of the same class (or a derived one) uses the
    // implicit member-wise copy unless the class declares a copy constructor.
    const bool copy_source = args.size() == 1 && types.is_record(args.front()->type) &&
                             (args.front()->type == type ||
                              ctx_.hierarchy.find_base(types.info(args.front()->type).decl, record).has_value());
    bool user_copy = false;
    for (const std::uint32_t id : info.constructors) {
        user_copy = user_copy || is_copy_constructor(ctx_, id, type);
    }
    if (copy_source && !user_copy) {
        auto source = ctx_.expressions->base_subobject(std::move(args.front()), record);
        out.push_back(stmt(range, BCopy{LvalueCloner::clone(*target), std::move(source), types.cells(type)}));
        if (info.has_header) {
            out.push_back(stmt(range, BInitHeaders{std::move(target), record}));
        }
        return true;
    }

    if (!info.user_constructors && !(copy_source && user_copy)) {
        if (!args.empty()) {
            ctx_.report(DiagnosticFactory::no_matching_function(range, info.name, ctx_.overloads->describe(args)));
            return false;
        }
        // `T()` value-initializes: zero, then default member initializers.
        out.push_back(stmt(range, BZero{LvalueCloner::clone(*target), types.cells(type)}));
        return default_initialize(std::move(target), type, false, range, out);
    }

    std::vector<Callee> ctors;
    ctors.reserve(info.constructors.size());
    for (const std::uint32_t id : info.constructors) {
        ctors.push_back(Callee{false, id});
    }
    for (const Callee& c : ctx_.templates->constructor_candidates(record, args, range)) {
        ctors.push_back(c);
    }
    if (how == Written::Copy && !copy_source) {
        const auto asks = [&](const Callee& c) { return ctx_.functions[c.id].is_explicit; };
        const bool explicit_ones = std::ranges::any_of(ctors, asks);
        std::erase_if(ctors, asks);
        if (explicit_ones && ctx_.overloads->rank(*args.front(), type) == ConversionRank::None) {
            ctx_.report(DiagnosticFactory::cannot_convert(range, types.name(args.front()->type), info.name));
            return false;
        }
    }
    if (args.empty()) {
        bool has_default = false;
        for (const std::uint32_t id : info.constructors) {
            has_default =
                has_default || ctx_.overloads->defaults(Callee{false, id}) == ctx_.functions[id].params.size();
        }
        if (!has_default) {
            ctx_.report(DiagnosticFactory::no_default_constructor(range, info.name));
            return false;
        }
    }
    auto chosen = ctx_.overloads->resolve(info.name, ctors, args, range);
    if (!chosen) {
        return false;
    }
    const Callee callee = *chosen;
    auto prepared = ctx_.overloads->prepare(callee, std::move(args), range);
    if (!prepared) {
        return false;
    }
    const FunctionInfo& fn = ctx_.functions[chosen->id];
    if (!ctx_.expressions->may_use(fn.access, record)) {
        ctx_.report(DiagnosticFactory::inaccessible_member(
            range, info.name, info.name, fn.access == ast::Access::Private ? "private" : "protected"));
        return false;
    }
    if (how == Written::Value && zeroes_first(callee.id)) {
        out.push_back(stmt(range, BZero{LvalueCloner::clone(*target), types.cells(type)}));
    }
    if (info.has_header) {
        out.push_back(stmt(range, BInitHeaders{LvalueCloner::clone(*target), record}));
    }
    if (!init_virtual_bases(*target, record, range, out)) {
        return false;
    }
    // Constructors set the headers to their own class as they run ([class.cdtor]);
    // with virtual bases they cannot (the layout is the complete object's), so
    // the complete object's headers are written again once it is built.
    BExprPtr restore = info.has_header && !info.virtual_base_offsets.empty() ? LvalueCloner::clone(*target) : nullptr;
    std::vector<BExprPtr> call_args;
    call_args.push_back(ExpressionBinder::make(types.pointer_to(type), false, range, BAddressOf{std::move(target)}));
    for (auto& a : *prepared) {
        call_args.push_back(std::move(a));
    }
    auto call = ctx_.expressions->make_call(callee, std::move(call_args), range);
    out.push_back(stmt(range, BExprStmt{std::move(*call)}));
    if (restore) {
        out.push_back(stmt(range, BInitHeaders{std::move(restore), record, true}));
    }
    return true;
}

bool InitializerBinder::init_virtual_bases(const BExpr& target, std::uint32_t record, SourceRange range,
                                           std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    for (const auto& [vbase, offset] : types.record_at(record).virtual_base_offsets) {
        auto slot = ctx_.expressions->base_subobject(LvalueCloner::clone(target), vbase);
        const RecordInfo& info = types.record_at(vbase);
        const bool ok = !info.user_constructors
                            ? default_initialize(std::move(slot), types.record_type(vbase), false, range, out, false)
                            : construct_base(std::move(slot), vbase, {}, range, out);
        if (!ok) {
            return false;
        }
        (void)offset;
    }
    return true;
}

bool InitializerBinder::default_initialize(BExprPtr target, TypeRef type, bool fresh_local, SourceRange range,
                                           std::vector<BStmt>& out, bool complete) {
    const Nesting nesting(ctx_);  // a member of a member of...
    if (ctx_.gave_up()) {
        return false;
    }
    TypeTable& types = ctx_.types;
    if (types.is_array(type)) {
        const TypeInfo info = types.info(type);
        if (!types.plain_init(info.target)) {
            for (std::uint32_t i = 0; i < info.count; ++i) {
                if (!default_initialize(element(*target, i), info.target, fresh_local, range, out)) {
                    return false;
                }
            }
            return true;
        }
        if (fresh_local) {
            out.push_back(stmt(range, BUninit{std::move(target), types.cells(type)}));
        }
        return true;
    }
    if (!types.is_record(type)) {
        if (fresh_local) {
            out.push_back(stmt(range, BUninit{std::move(target), std::max<std::uint32_t>(1, types.cells(type))}));
        }
        return true;
    }
    const RecordInfo& info = types.record(type);
    if (info.user_constructors && !info.plain_init) {
        if (fresh_local) {
            out.push_back(stmt(range, BUninit{LvalueCloner::clone(*target), types.cells(type)}));
        }
        return construct(std::move(target), type, {}, range, out, Written::Default);
    }
    if (complete && info.is_abstract) {
        return construct(std::move(target), type, {}, range, out, Written::Default);  // reports
    }
    if (fresh_local) {
        out.push_back(stmt(range, BUninit{LvalueCloner::clone(*target), types.cells(type)}));
    }
    if (info.plain_init) {
        return true;
    }
    if (complete && info.has_header) {
        out.push_back(stmt(range, BInitHeaders{LvalueCloner::clone(*target), types.info(type).decl}));
    }
    if (complete && !init_virtual_bases(*target, types.info(type).decl, range, out)) {
        return false;
    }
    // Implicit default constructor: bases, then members with initializers or constructors.
    // Once the bases are built the object is of this class again ([class.cdtor]):
    // their constructors set the headers to their own classes.
    const bool own_headers = info.has_header && !info.bases.empty() && (complete || info.virtual_base_offsets.empty());
    const std::uint32_t own_record = types.info(type).decl;
    const auto bases = info.bases;  // copy: binding may add types
    for (const BaseInfo& base : bases) {
        if (base.is_virtual) {
            continue;  // initialized once, by the complete object
        }
        const RecordInfo& base_info = types.record_at(base.record);
        const bool ok = !base_info.user_constructors
                            ? default_initialize(base_of(*target, base), base.type, false, range, out, false)
                            : construct_base(base_of(*target, base), base.record, {}, range, out);
        if (!ok) {
            return false;
        }
    }
    if (own_headers) {
        out.push_back(stmt(range, BInitHeaders{LvalueCloner::clone(*target), own_record, true}));
    }
    const auto fields = info.fields;
    for (const FieldInfo& field : fields) {
        auto slot = field_of(*target, field);
        if (field.default_init != nullptr) {
            if (!initialize_default(std::move(slot), *target, field, out)) {
                return false;
            }
        } else if (field.reference) {
            return bind_reference_member(std::move(slot), field, nullptr, range, out);
        } else if (types.is_record(field.type) || types.is_array(field.type)) {
            if (!default_initialize(std::move(slot), field.type, false, range, out)) {
                return false;
            }
        }
    }
    return true;
}

bool InitializerBinder::initialize_default(BExprPtr slot, const BExpr& object, const FieldInfo& field,
                                           std::vector<BStmt>& out) {
    const DefaultMemberInit inside(ctx_, ctx_.types.info(object.type).decl, field, object);
    if (field.reference) {
        return bind_reference_member(std::move(slot), field, field.default_init->init.get(), field.range, out);
    }
    return initialize(std::move(slot), field.type, *field.default_init, false, out);
}

bool InitializerBinder::bind_reference_member(BExprPtr slot, const FieldInfo& field, const ast::Expr* init,
                                              SourceRange range, std::vector<BStmt>& out) {
    if (init != nullptr) {
        if (const auto* const list = std::get_if<ast::InitList>(&init->node)) {  // `{x}`
            init = list->elements.size() == 1 ? &list->elements.front() : nullptr;
        }
    }
    if (init == nullptr || !field.reference) {
        ctx_.report(DiagnosticFactory::uninitialized_const(range, field.name));
        return false;
    }
    return bind_reference(std::move(slot), *field.reference, *init, out);
}

bool InitializerBinder::bind_reference(BExprPtr slot, TypeRef reference_type, const ast::Expr& init,
                                       std::vector<BStmt>& out) {
    auto value = ctx_.expressions->bind(init);
    return value && bind_reference_to(std::move(slot), reference_type, std::move(value), out);
}

bool InitializerBinder::bind_reference_to(BExprPtr slot, TypeRef reference_type, BExprPtr value,
                                          std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    const TypeInfo ref = types.info(reference_type);
    const SourceRange range = value->range;
    if (ctx_.overloads->reference_operator(value->type, reference_type) || types.is_record(ref.target)) {
        value = ctx_.expressions->convert_object(std::move(value), ref.target);
        if (!value) {
            return false;
        }
    }
    if (value->lvalue && types.is_record(value->type) && value->type != ref.target && types.is_record(ref.target) &&
        ctx_.hierarchy.find_base(types.info(value->type).decl, types.info(ref.target).decl)) {
        value = ctx_.expressions->base_subobject(std::move(value), types.info(ref.target).decl);
    }
    if (value->lvalue && value->type == ref.target && (ref.target_const || !value->is_const)) {
        auto address = ExpressionBinder::make(types.pointer_to(ref.target, ref.target_const), false, range,
                                              BAddressOf{std::move(value)});
        out.push_back(stmt(range, BStore{std::move(slot), std::move(address)}));
        return true;
    }
    if (!ref.target_const) {
        ctx_.report(DiagnosticFactory::reference_needs_lvalue(range, types.name(reference_type)));
        return false;
    }
    BExprPtr object;
    if (types.is_record(ref.target)) {
        if (value->type != ref.target) {  // what an implicit conversion makes of it
            if (ctx_.overloads->rank(*value, ref.target) == ConversionRank::None) {
                ctx_.report(DiagnosticFactory::cannot_convert(range, types.name(value->type), types.name(ref.target)));
                return false;
            }
            std::vector<BExprPtr> one;
            one.push_back(std::move(value));
            value = ctx_.expressions->construct_temporary(ref.target, std::move(one), range);
            if (!value) {
                return false;
            }
        }
        object = std::move(value);  // a temporary record (e.g. a call result)
    } else {
        auto converted = ctx_.expressions->convert_to(ctx_.expressions->to_rvalue(std::move(value)), ref.target);
        if (!converted) {
            return false;
        }
        object = ctx_.expressions->materialize(std::move(converted));
    }
    auto address =
        ExpressionBinder::make(types.pointer_to(ref.target, true), false, range, BAddressOf{std::move(object)});
    out.push_back(stmt(range, BStore{std::move(slot), std::move(address)}));
    return true;
}

bool InitializerBinder::trivial_default_initialization(TypeRef type) const {
    const TypeTable& types = ctx_.types;
    if (types.is_array(type)) {
        return trivial_default_initialization(types.info(type).target);
    }
    if (!types.is_record(type)) {
        return true;
    }
    const RecordInfo& info = types.record(type);
    if (info.user_constructors && !info.plain_init) {
        return false;
    }
    for (const BaseInfo& base : info.bases) {
        if (base.is_virtual || !trivial_default_initialization(base.type)) {
            return false;
        }
    }
    return std::ranges::all_of(info.fields, [&](const FieldInfo& field) {
        return field.default_init == nullptr && trivial_default_initialization(field.type);
    });
}

bool InitializerBinder::needs_destruction(TypeRef type) const {
    const TypeTable& types = ctx_.types;
    if (types.is_array(type)) {
        return needs_destruction(types.info(type).target);
    }
    if (!types.is_record(type)) {
        return false;
    }
    return types.record(type).destructor.has_value();
}

void InitializerBinder::destroy(BExprPtr target, TypeRef type, std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    const SourceRange range = target->range;
    if (types.is_array(type)) {
        const TypeInfo info = types.info(type);
        for (std::uint32_t i = info.count; i-- > 0;) {
            destroy(element(*target, i), info.target, out);
        }
        return;
    }
    if (!types.is_record(type)) {
        return;
    }
    const RecordInfo& info = types.record(type);
    if (!info.destructor) {
        return;
    }
    std::vector<BExprPtr> args;
    args.push_back(ExpressionBinder::make(types.pointer_to(type), false, range, BAddressOf{std::move(target)}));
    auto call = ctx_.expressions->make_call(Callee{false, *info.destructor}, std::move(args), range);
    out.push_back(stmt(range, BExprStmt{std::move(*call)}));
}

bool InitializerBinder::construct_members(std::uint32_t record, const ast::FunctionDecl* decl, std::vector<BStmt>*& out,
                                          Inherited* inherited) {
    TypeTable& types = ctx_.types;
    const SourceRange range = decl != nullptr ? decl->range : SourceRange{};
    auto self = ctx_.expressions->this_object(range);
    if (!self) {
        return false;
    }
    std::vector<const ast::MemberInit*> unused;
    if (decl != nullptr) {
        for (const auto& init : decl->inits) {
            unused.push_back(&init);
        }
    }
    auto take = [&](const auto& names) -> const ast::MemberInit* {
        const auto it = std::ranges::find_if(unused, names);
        if (it == unused.end()) {
            return nullptr;
        }
        const ast::MemberInit* found = *it;
        unused.erase(it);
        return found;
    };
    // A class is named as in its definition, or by another name that stands for it (`typedef Base<int> Super;`).
    std::map<const ast::MemberInit*, TypeRef> written;  // `Base<int>(3)`: with its arguments
    for (const ast::MemberInit* const init : unused) {
        if (init->type != nullptr) {
            const auto type = ctx_.type_resolver->resolve_spec(*init->type);
            if (!type) {
                return false;
            }
            written[init] = type->type;
        }
    }
    const auto names_class = [&](const ast::MemberInit* init, std::uint32_t named) {
        if (const auto it = written.find(init); it != written.end()) {
            return it->second == types.record_type(named);
        }
        if (init->name == types.record_at(named).own_name) {
            return true;
        }
        const Symbol* const symbol = ctx_.symbols.lookup(init->name);
        return symbol != nullptr && symbol->kind == SymbolKind::Type && symbol->type == types.record_type(named);
    };
    auto bind_args = [&](const ast::MemberInit& init) -> std::optional<std::vector<BExprPtr>> {
        std::vector<BExprPtr> args;
        for (const auto& a : init.args) {
            auto bound = ctx_.expressions->bind(a);
            if (!bound) {
                return std::nullopt;
            }
            args.push_back(std::move(bound));
        }
        return args;
    };

    const auto default_is_written_by_compiler = [&](const RecordInfo& base) {
        return !base.user_constructors ||
               std::ranges::any_of(base.constructors, [&](std::uint32_t id) { return zeroes_first(id); });
    };
    // `object` is complete: its temporaries end, and if an exception leaves what follows, it is destroyed.
    const auto built = [&](BExprPtr object) {
        for (BStmt& cleanup : ctx_.statements->release_temporaries(0)) {
            out->push_back(std::move(cleanup));
        }
        const TypeRef type = object->type;
        if (!needs_destruction(type) || (types.is_record(type) && !types.record(type).virtual_base_offsets.empty())) {
            return;
        }
        BBlock rest;
        destroy(std::move(object), type, rest.unwind);
        out->push_back(stmt(range, std::move(rest)));
        out = &std::get<BBlock>(out->back().node).statements;
    };
    const RecordInfo info = types.record_at(record);  // copy: binding may add types
    // `A() : A(0) {}` delegates the whole construction to another constructor.
    const auto delegation =
        std::ranges::find_if(unused, [&](const ast::MemberInit* init) { return names_class(init, record); });
    if (delegation != unused.end()) {
        const ast::MemberInit& init = **delegation;
        if (!ctx_.features.allow(Feature::DelegatingConstructors, init.range)) {
            return false;
        }
        if (unused.size() != 1) {
            ctx_.report(
                DiagnosticFactory::unsupported_syntax(init.range, "delegating constructor with other initializers"));
            return false;
        }
        auto args = bind_args(init);
        if (!args) {
            return false;
        }
        auto object = LvalueCloner::clone(*self);
        const bool delegated = construct_base(std::move(self), record, std::move(*args), init.range, *out);
        built(std::move(object));
        return delegated;
    }
    bool ok = true;
    for (const BaseInfo& base : info.bases) {
        const ast::MemberInit* init = take([&](const ast::MemberInit* i) { return names_class(i, base.record); });
        auto slot = base_of(*self, base);
        if (base.is_virtual) {
            continue;  // constructed with the complete object
        }
        auto object = LvalueCloner::clone(*slot);
        const RecordInfo& base_info = types.record_at(base.record);
        if (inherited != nullptr && ctx_.functions[inherited->constructor].record == base.record) {
            ok = construct_base(std::move(slot), base.record, std::move(inherited->args), range, *out,
                                inherited->constructor) &&
                 ok;
        } else if (init != nullptr) {
            auto args = bind_args(*init);
            if (!args) {
                ok = false;
                continue;
            }
            if (args->empty() && base_info.virtual_base_offsets.empty() && default_is_written_by_compiler(base_info)) {
                out->push_back(stmt(init->range, BZero{LvalueCloner::clone(*slot), types.cells(base.type)}));
            }
            ok = (!base_info.user_constructors && args->empty()
                      ? default_initialize(std::move(slot), base.type, false, init->range, *out, false)
                      : construct_base(std::move(slot), base.record, std::move(*args), init->range, *out)) &&
                 ok;
        } else if (base_info.user_constructors) {
            ok = construct_base(std::move(slot), base.record, {}, range, *out) && ok;
        } else {
            ok = default_initialize(std::move(slot), base.type, false, range, *out, false) && ok;
        }
        built(std::move(object));
    }
    // The bases are built: from here (members, body) the object is of this
    // class, and virtual calls reach this class's overriders ([class.cdtor]).
    // Not with virtual bases, whose place depends on the complete object.
    if (info.has_header && info.virtual_base_offsets.empty()) {
        out->push_back(stmt(range, BInitHeaders{LvalueCloner::clone(*self), record, true}));
    }
    for (const FieldInfo& field : info.fields) {
        const ast::MemberInit* init = take([&](const ast::MemberInit* i) { return i->name == field.name; });
        auto slot = field_of(*self, field);
        auto object = LvalueCloner::clone(*slot);
        if (init != nullptr) {
            auto args = bind_args(*init);
            if (!args) {
                ok = false;
                continue;
            }
            if (field.reference) {
                if (args->size() != 1) {
                    ok = bind_reference_member(std::move(slot), field, nullptr, init->range, *out);
                } else if (!args->front()->lvalue ||
                           (args->front()->expiring && types.info(*field.reference).count != 1)) {
                    // [class.base.init]: the temporary would end before the object.
                    ctx_.report(DiagnosticFactory::reference_needs_lvalue(init->range, types.name(*field.reference)));
                    ok = false;
                } else {
                    ok = bind_reference_to(std::move(slot), *field.reference, std::move(args->front()), *out) && ok;
                }
            } else if (types.is_record(field.type)) {
                ok = construct(std::move(slot), field.type, std::move(*args), init->range, *out) && ok;
            } else if (args->size() == 1) {
                ok = initialize_from(std::move(slot), field.type, std::move(args->front()), *out) && ok;
            } else if (args->empty()) {
                out->push_back(
                    stmt(init->range, BZero{std::move(slot), std::max<std::uint32_t>(1, types.cells(field.type))}));
            } else {
                ctx_.report(DiagnosticFactory::too_many_initializers(init->range, 1, args->size()));
                ok = false;
            }
        } else if (field.default_init != nullptr) {
            ok = initialize_default(std::move(slot), *self, field, *out) && ok;
        } else if (field.reference) {
            ok = bind_reference_member(std::move(slot), field, nullptr, range, *out);
        } else if (types.is_record(field.type) || types.is_array(field.type)) {
            ok = default_initialize(std::move(slot), field.type, false, range, *out) && ok;
        }
        built(std::move(object));
    }
    for (const ast::MemberInit* init : unused) {
        ctx_.report(DiagnosticFactory::no_member(init->range, info.name, init->name, std::nullopt));
        ok = false;
    }
    return ok;
}

bool InitializerBinder::construct_base(BExprPtr target, std::uint32_t base_record, std::vector<BExprPtr> args,
                                       SourceRange range, std::vector<BStmt>& out, std::optional<std::uint32_t> only) {
    // Like construct(), but for a base subobject: the complete object
    // already has its headers.
    TypeTable& types = ctx_.types;
    const RecordInfo& info = types.record_at(base_record);
    const TypeRef type = types.record_type(base_record);
    std::vector<Callee> ctors;
    if (only) {
        ctors.push_back(Callee{false, *only});
    } else {
        ctors.reserve(info.constructors.size());
        for (const std::uint32_t id : info.constructors) {
            ctors.push_back(Callee{false, id});
        }
        for (const Callee& c : ctx_.templates->constructor_candidates(base_record, args, range)) {
            ctors.push_back(c);
        }
    }
    if (ctors.empty()) {
        ctx_.report(DiagnosticFactory::no_matching_function(range, info.name, ctx_.overloads->describe(args)));
        return false;
    }
    if (args.empty()) {
        bool has_default = false;
        for (const std::uint32_t id : info.constructors) {
            has_default =
                has_default || ctx_.overloads->defaults(Callee{false, id}) == ctx_.functions[id].params.size();
        }
        if (!has_default) {
            ctx_.report(DiagnosticFactory::no_default_constructor(range, info.name));
            return false;
        }
    }
    auto chosen = ctx_.overloads->resolve(info.name, ctors, args, range);
    if (!chosen) {
        return false;
    }
    const Callee callee = *chosen;
    auto prepared = ctx_.overloads->prepare(callee, std::move(args), range);
    if (!prepared) {
        return false;
    }
    std::vector<BExprPtr> call_args;
    call_args.push_back(ExpressionBinder::make(types.pointer_to(type), false, range, BAddressOf{std::move(target)}));
    for (auto& a : *prepared) {
        call_args.push_back(std::move(a));
    }
    auto call = ctx_.expressions->make_call(callee, std::move(call_args), range);
    out.push_back(stmt(range, BExprStmt{std::move(*call)}));
    return true;
}

bool InitializerBinder::transfer(BExprPtr target, BExprPtr source, TypeRef type, Transfer how,
                                 std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    TypeRef object = type;
    while (types.is_array(object)) {
        object = types.info(object).target;
    }
    const bool trivial = !types.is_record(object) ||
                         (how.assign ? types.record(object).trivial_assign : types.record(object).trivial_copy);
    if (trivial) {
        out.push_back(stmt(SourceRange{}, BCopy{std::move(target), std::move(source), types.cells(type)}));
        return true;
    }
    if (types.is_array(type)) {
        const TypeInfo array = types.info(type);
        bool ok = true;
        for (std::uint32_t i = 0; i < array.count; ++i) {
            ok = transfer(element(*target, i), element(*source, i), array.target, how, out) && ok;
        }
        return ok;
    }
    source->expiring = how.move;  // T(T&&) or operator=(T&&) if T has one
    std::vector<BExprPtr> args;
    args.push_back(std::move(source));
    if (!how.assign) {
        return construct(std::move(target), type, std::move(args), SourceRange{}, out);
    }
    auto call = ctx_.expressions->call_method(std::move(target), "operator=", std::move(args), SourceRange{});
    if (!call) {
        return false;
    }
    out.push_back(stmt(SourceRange{}, BExprStmt{std::move(*call)}));
    return true;
}

bool InitializerBinder::copy_members(std::uint32_t record, BExprPtr other, bool move, std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    auto self = ctx_.expressions->this_object(SourceRange{});
    if (!self) {
        return false;
    }
    const RecordInfo info = types.record_at(record);
    bool ok = true;
    for (const BaseInfo& base : info.bases) {
        if (base.is_virtual) {
            continue;
        }
        const RecordInfo& bi = types.record_at(base.record);
        auto target = base_of(*self, base);
        auto source = base_of(*other, base);
        if (bi.trivial_copy) {
            out.push_back(stmt(SourceRange{}, BCopy{std::move(target), std::move(source), bi.nv_size}));
        } else {
            source->expiring = move;
            std::vector<BExprPtr> args;
            args.push_back(std::move(source));
            ok = construct_base(std::move(target), base.record, std::move(args), SourceRange{}, out) && ok;
        }
    }
    for (const FieldInfo& field : info.fields) {
        ok = transfer(field_of(*self, field), field_of(*other, field), field.type, {false, move}, out) && ok;
    }
    return ok;
}

bool InitializerBinder::assign_members(std::uint32_t record, BExprPtr other, bool move, std::vector<BStmt>& out) {
    auto self = ctx_.expressions->this_object(SourceRange{});
    if (!self) {
        return false;
    }
    const RecordInfo info = ctx_.types.record_at(record);
    bool ok = true;
    for (const BaseInfo& base : info.bases) {
        if (!base.is_virtual) {
            ok = transfer(base_of(*self, base), base_of(*other, base), base.type, {true, move}, out) && ok;
        }
    }
    for (const FieldInfo& field : info.fields) {
        ok = transfer(field_of(*self, field), field_of(*other, field), field.type, {true, move}, out) && ok;
    }
    return ok;
}

void InitializerBinder::destroy_members(std::uint32_t record, std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    auto self = ctx_.expressions->this_object(SourceRange{});
    if (!self) {
        return;
    }
    const RecordInfo info = types.record_at(record);
    for (auto field = info.fields.rbegin(); field != info.fields.rend(); ++field) {
        if (needs_destruction(field->type)) {
            destroy(field_of(*self, *field), field->type, out);
        }
    }
    for (auto base = info.bases.rbegin(); base != info.bases.rend(); ++base) {
        if (!base->is_virtual && needs_destruction(base->type)) {
            destroy(base_of(*self, *base), base->type, out);
        }
    }
}

}  // namespace cppi::sema
