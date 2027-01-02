/// @file DeclarationBinder.cpp
/// @brief Implementation of DeclarationBinder.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/DeclarationBinder.hpp"

#include "sema/CaptureAnalysis.hpp"
#include "sema/ExpressionBinder.hpp"
#include "sema/InitializerBinder.hpp"
#include "sema/InsideClass.hpp"
#include "sema/Intrinsics.hpp"
#include "sema/LibraryScope.hpp"
#include "sema/LvalueCloner.hpp"
#include "sema/Nesting.hpp"
#include "sema/OverloadResolver.hpp"
#include "sema/PendingBodies.hpp"
#include "sema/StatementBinder.hpp"
#include "sema/TemplateEngine.hpp"
#include "sema/UsingBinder.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/NameSuggester.hpp"
#include "support/Overloaded.hpp"

#include <algorithm>
#include <iterator>
#include <utility>
#include <variant>

namespace cppi::sema {

using detail::DiagnosticFactory;
using detail::NameSuggester;

namespace {

BStmt wrap(SourceRange range, auto node) {
    BStmt s;
    s.range = range;
    s.node.emplace<decltype(node)>(std::move(node));  // an assignment would build another variant first
    return s;
}

std::uint32_t align_to(std::uint32_t value, std::uint32_t alignment) {
    return alignment <= 1 ? value : (value + alignment - 1) / alignment * alignment;
}

}  // namespace

// =============================================================================
// Host
// =============================================================================

void DeclarationBinder::register_host() {
    TypeTable& types = ctx_.types;
    Scope& global = ctx_.symbols.global();
    for (std::uint16_t id = types::kFirstUserType;; ++id) {
        const auto* e = ctx_.host.find_enum(TypeId{id});
        if (e == nullptr) {
            break;
        }
        EnumInfo info;
        info.name = e->name;
        info.host_id = TypeId{id};
        for (std::size_t i = 0; i < e->enumerators.size(); ++i) {
            info.enumerators.emplace_back(e->enumerators[i], static_cast<std::int64_t>(i));
        }
        const TypeRef type = types.add_enum(std::move(info));
        types.map_host_enum(TypeId{id}, type);
        Symbol t;
        t.kind = SymbolKind::Type;
        t.type = type;
        global.add(e->name, t);
        for (std::size_t i = 0; i < e->enumerators.size(); ++i) {
            Symbol c;
            c.kind = SymbolKind::Constant;
            c.type = type;
            c.value = static_cast<std::int64_t>(i);
            global.add(e->enumerators[i], c);
        }
    }
    for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(Intrinsic::Count); ++i) {
        Symbol f;
        f.kind = SymbolKind::Functions;
        f.functions.push_back(Callee{false, i, true});
        global.add(std::string(Intrinsics::info(static_cast<Intrinsic>(i), types).name), f);
    }
    for (std::uint32_t i = 0; i < ctx_.host.function_count(); ++i) {
        Symbol f;
        f.kind = SymbolKind::Functions;
        f.functions.push_back(Callee{true, i});
        global.add(ctx_.host.function(FunctionId{i}).name, f);
    }
}

// =============================================================================
// Variables
// =============================================================================

void DeclarationBinder::bind_variables(const ast::DeclStmt& decl, SourceRange range, std::vector<BStmt>*& out) {
    for (const auto& var : decl.vars) {
        declare_variable(decl.type, var, range, out, nullptr);
    }
}

bool DeclarationBinder::bind_loop_variable(const ast::DeclStmt& decl, BExprPtr element, SourceRange range,
                                           std::vector<BStmt>*& out) {
    if (decl.vars.size() != 1) {
        return false;
    }
    return declare_variable(decl.type, decl.vars.front(), range, out, std::move(element));
}

std::optional<std::string> DeclarationBinder::declare_hidden(BExprPtr value, SourceRange range,
                                                             std::vector<BStmt>*& out) {
    ast::TypeSpec spec;
    spec.name = "auto";
    spec.range = range;
    ast::VarDeclarator var;
    var.declarator.name = "__hidden@" + std::to_string(++hidden_variables_);
    var.declarator.range = range;
    return declare_object(spec, var, range, out, std::move(value), false) ? std::optional(var.declarator.name)
                                                                          : std::nullopt;
}

bool DeclarationBinder::declare_variable(const ast::TypeSpec& spec, const ast::VarDeclarator& var, SourceRange range,
                                         std::vector<BStmt>*& out, BExprPtr loop_element) {
    const bool global = ctx_.symbols.at_global_scope() && ctx_.fn->function == 0;
    if (!spec.is_static || global || !var.declarator.scope.empty()) {
        return declare_object(spec, var, range, out, std::move(loop_element), global);
    }
    // A static local variable: it lives as the global ones do, and is initialized the first time.
    std::vector<BStmt> first_time;
    std::vector<BStmt>* initialization = &first_time;
    if (!ctx_.features.allow(Feature::StaticLocals, range) ||
        !declare_object(spec, var, range, initialization, nullptr, true)) {
        return false;
    }
    initialize_once(std::move(first_time), range, *out);
    return true;
}

bool DeclarationBinder::declare_object(const ast::TypeSpec& spec, const ast::VarDeclarator& var, SourceRange range,
                                       std::vector<BStmt>*& out, BExprPtr loop_element, bool lasting) {
    TypeTable& types = ctx_.types;
    // `auto [x, y] = e;` declares a hidden variable holding e; x and y refer into it.
    const std::string hidden =
        var.declarator.bindings.empty() ? std::string() : "__binding@" + std::to_string(++hidden_variables_);
    const std::string& name = var.declarator.bindings.empty() ? var.declarator.name : hidden;
    // Temporaries of the initializer die at the end of the declaration.
    const std::size_t temps_mark = ctx_.fn->temporaries.size();
    if (!var.declarator.bindings.empty() && spec.name != "auto") {
        ctx_.report(
            DiagnosticFactory::declaration_not_allowed(var.declarator.range, "structured binding without auto"));
        return false;
    }
    if (!var.declarator.scope.empty()) {
        return define_static_member(spec, var, range, out);
    }
    auto poison_name = [&]() {
        Symbol p;
        p.kind = SymbolKind::Poisoned;
        ctx_.symbols.current().add(name, p);
    };
    // Note: every early exit below reports why.

    const auto type_of = [&]() -> std::optional<ResolvedType> {
        if (spec.decltype_auto) {  // `decltype(auto) x = f();` is `decltype(f()) x = f();`
            const ast::Expr* const init =
                var.style == ast::InitStyle::Direct && !var.args.empty() ? &var.args.front() : var.init.get();
            if (init == nullptr) {
                ctx_.report(DiagnosticFactory::uninitialized_const(var.declarator.range, name));
                return std::nullopt;
            }
            return ctx_.expressions->decltype_of(*init);
        }
        return ctx_.templates->lacks_arguments(spec) && var.declarator.parts.empty()
                   ? deduce_class(spec, var)
                   : ctx_.type_resolver->resolve(spec, var.declarator);
    };
    auto resolved = type_of();
    if (!resolved) {
        poison_name();
        return false;
    }

    // `auto`: the initializer decides the type.
    BExprPtr bound_init = std::move(loop_element);
    if (resolved->is_auto) {
        if (!bound_init) {
            if (var.style == ast::InitStyle::None || (var.style == ast::InitStyle::Direct && var.args.size() != 1)) {
                ctx_.report(DiagnosticFactory::uninitialized_const(var.declarator.range, name));
                poison_name();
                return false;
            }
            const ast::Expr* init = var.style == ast::InitStyle::Direct ? &var.args.front() : var.init.get();
            if (const auto* list = std::get_if<ast::InitList>(&init->node)) {
                if (list->elements.size() != 1) {
                    ctx_.report(DiagnosticFactory::too_many_initializers(init->range, 1, list->elements.size()));
                    poison_name();
                    return false;
                }
                init = &list->elements.front();
            }
            bound_init = ctx_.expressions->bind(*init);
            if (!bound_init) {
                poison_name();
                return false;
            }
        }
        const auto& parts = var.declarator.parts;
        // `auto&& x = a;` refers to `a` too; what the initializer makes is an object of its own here.
        const bool forwarded = parts.size() == 1 && parts[0].kind == ast::DeclaratorKind::RvalueReference &&
                               bound_init->lvalue && !ExpressionBinder::makes_object(*bound_init);
        const bool auto_reference = forwarded || (parts.size() == 1 && parts[0].kind == ast::DeclaratorKind::Reference);
        const bool auto_pointer = parts.size() == 1 && parts[0].kind == ast::DeclaratorKind::Pointer;
        const bool keep_array = !var.declarator.bindings.empty() && types.is_array(bound_init->type);
        if (!auto_reference && !keep_array &&
            (types.is_array(bound_init->type) || !types.is_record(bound_init->type))) {
            bound_init = ctx_.expressions->to_rvalue(std::move(bound_init));
        }
        if (types.is_void(bound_init->type) || types.kind(bound_init->type) == TypeKind::Nullptr) {
            ctx_.report(DiagnosticFactory::cannot_convert(bound_init->range, types.name(bound_init->type), "auto"));
            poison_name();
            return false;
        }
        if (auto_reference) {
            // auto& binds to an lvalue of the initializer's own type.
            const bool target_const = resolved->is_const || bound_init->is_const;
            resolved->type = types.reference_to(bound_init->type, target_const, forwarded && bound_init->expiring);
            resolved->is_const = false;
        } else if (auto_pointer && !types.is_pointer(bound_init->type)) {
            ctx_.report(DiagnosticFactory::cannot_convert(bound_init->range, types.name(bound_init->type), "auto*"));
            poison_name();
            return false;
        } else {
            resolved->type = bound_init->type;
        }
        resolved->is_auto = false;
        if (keep_array) {
            // `auto [a, b] = arr;` copies the array.
            const TypeRef array = bound_init->type;
            const std::uint32_t cells = types.cells(array);
            std::uint32_t offset = 0;
            if (lasting) {
                offset = ctx_.program.global_cells;
                ctx_.program.global_cells += cells;
            } else {
                offset = ctx_.allocate_local(cells);
            }
            Symbol whole;
            whole.kind = SymbolKind::Variable;
            whole.type = array;
            whole.global = lasting;
            whole.offset = offset;
            BVar slot;
            slot.offset = offset;
            slot.global = lasting;
            slot.cells = cells;
            out->push_back(
                wrap(range, BCopy{ExpressionBinder::make(array, true, range, slot), std::move(bound_init), cells}));
            return bind_structured(whole, var, range, *out);
        }
    }

    TypeRef type = resolved->type;
    if (types.is_void(type)) {
        ctx_.report(DiagnosticFactory::declaration_not_allowed(var.declarator.range, "variable of type void"));
        poison_name();
        return false;
    }
    // `int a[] = {1, 2, 3};` and `char s[] = "hi";`
    if (types.is_array(type) && types.info(type).count == 0) {
        std::uint32_t count = 0;
        const ast::Expr* init = var.init.get();
        if (init != nullptr) {
            if (const auto* list = std::get_if<ast::InitList>(&init->node)) {
                count = static_cast<std::uint32_t>(list->elements.size());
            } else if (const auto* str = std::get_if<ast::StringLiteral>(&init->node)) {
                count = static_cast<std::uint32_t>(str->value.size() + 1);
            }
        }
        if (count == 0) {
            ctx_.report(DiagnosticFactory::invalid_array_size(var.declarator.range, std::nullopt));
            poison_name();
            return false;
        }
        type = types.array_of(types.info(type).target, count);
    }
    if (types.is_record(type) && !types.record(type).complete) {
        ctx_.report(DiagnosticFactory::unknown_type(var.declarator.range, types.name(type), std::nullopt));
        poison_name();
        return false;
    }
    const bool reference = types.is_reference(type);
    if (!bound_init && var.style == ast::InitStyle::None &&
        (reference || (resolved->is_const && (types.is_scalar(type) || types.is_array(type))))) {
        ctx_.report(DiagnosticFactory::uninitialized_const(var.declarator.range, name));
        poison_name();
        return false;
    }

    std::optional<std::uint32_t> reserved;  // the place of a global, when its value had to know it
    bool built_in_place = false;            // a global built directly by what gives its value

    // Copy elision: `T x = T(...)` or `T x = make()` builds the object right
    // in x's place; the temporary's slot becomes the variable. A value that names the variable itself
    // (`std::function<int(int)> f = [&](int n) { return f(n - 1); };`) needs it declared first.
    if (!bound_init && !reference && types.is_record(type) && var.style == ast::InitStyle::Copy && var.init &&
        !std::holds_alternative<ast::InitList>(var.init->node) && !CaptureAnalysis::names(*var.init).contains(name)) {
        if (lasting && std::holds_alternative<ast::ConditionalExpr>(var.init->node)) {
            // `Cow c = old ? Cow(9) : buy();`: both sides create it in the global.
            reserved = ctx_.program.global_cells;
            const std::uint32_t size = std::max<std::uint32_t>(1, types.cells(type));
            ctx_.program.global_cells += size;
            const auto global = [&] {
                BVar target;
                target.offset = *reserved;
                target.global = true;
                target.cells = size;
                return ExpressionBinder::make(type, true, range, target);
            };
            bound_init = ctx_.expressions->bind_result(*var.init, type, global, built_in_place);
        } else {
            bound_init = ctx_.expressions->bind(*var.init);
        }
        if (!bound_init) {
            poison_name();
            return false;
        }
    }
    std::optional<std::uint32_t> adopted;
    std::vector<BStmt> adopted_init;
    if (built_in_place) {
        BStmt run;
        run.range = range;
        run.node = BExprStmt{std::move(*bound_init)};
        adopted_init.push_back(std::move(run));
        bound_init.reset();
    }
    if (bound_init && !lasting && !reference && types.is_record(type) && bound_init->type == type &&
        bound_init->expiring) {
        adopted = ExpressionBinder::object_slot(*bound_init);
        if (auto* temp = std::get_if<BTemp>(&bound_init->node); temp != nullptr && adopted) {
            adopted_init = std::move(temp->init_stmts);
        } else if (adopted) {
            BStmt run;
            run.range = range;
            run.node = BExprStmt{std::move(*bound_init)};
            adopted_init.push_back(std::move(run));
        }
        if (adopted) {
            auto& temps = ctx_.fn->temporaries;
            for (auto it = temps.begin(); it != temps.end(); ++it) {
                if (it->offset == *adopted) {
                    temps.erase(it);  // destroyed with the variable instead
                    break;
                }
            }
        }
    }

    const std::uint32_t cells = reference ? 1 : std::max<std::uint32_t>(1, types.cells(type));
    std::uint32_t offset = 0;
    if (adopted) {
        offset = *adopted;
    } else if (reserved) {
        offset = *reserved;
    } else if (lasting) {
        offset = ctx_.program.global_cells;
        ctx_.program.global_cells += cells;
    } else {
        offset = ctx_.allocate_local(cells);
    }
    if (!adopted && lasting && bound_init && types.is_record(type) && bound_init->type == type &&
        bound_init->expiring) {
        if (auto* call = std::get_if<BCall>(&bound_init->node); call != nullptr && call->result_temp) {
            // The function writes its result straight into the global.
            auto& temps = ctx_.fn->temporaries;
            for (auto it = temps.begin(); it != temps.end(); ++it) {
                if (it->offset == *call->result_temp) {
                    temps.erase(it);
                    break;
                }
            }
            BVar target;
            target.offset = offset;
            target.global = true;
            target.cells = cells;
            call->result_temp.reset();
            call->result_target = ExpressionBinder::make(type, true, range, target);
            BStmt run;
            run.range = range;
            run.node = BExprStmt{std::move(*bound_init)};
            adopted_init.push_back(std::move(run));
            built_in_place = true;
        }
    }

    Symbol symbol;
    symbol.kind = SymbolKind::Variable;
    symbol.range = var.declarator.range;
    symbol.global = lasting;
    symbol.reference = reference;
    symbol.rvalue_reference = types.is_rvalue_reference(type);
    symbol.offset = offset;
    symbol.type = reference ? types.info(type).target : type;
    symbol.is_const = reference ? types.info(type).target_const : resolved->is_const;
    Symbol* declared = ctx_.symbols.current().add(name, symbol);
    if (declared == nullptr) {
        Symbol* existing = ctx_.symbols.current().find(name);
        if (existing == nullptr || existing->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::redefinition(var.declarator.range, name));
        }
        return false;
    }
    if (name.find('@') != std::string::npos) {
        // Debuggers do not show what the program does not name.
    } else if (lasting) {
        ctx_.program.globals.push_back(GlobalDebug{name, offset, symbol.type, ctx_.library_depth > 0});
    } else {
        ctx_.program.functions[ctx_.fn->function].locals.push_back(
            LocalDebug{name, offset, symbol.type, reference,
                       SourceRange{var.declarator.range.begin, ctx_.symbols.current().end()}});
    }

    // The slot itself (for references: the cell holding the address).
    BVar slot;
    slot.offset = offset;
    slot.global = lasting;
    slot.cells = cells;
    slot.name = name;
    auto target = ExpressionBinder::make(reference ? types.pointer_to(symbol.type, symbol.is_const) : type, true,
                                         var.declarator.range, slot);

    const std::size_t first = out->size();
    bool ok = true;
    if (adopted || built_in_place) {
        for (auto& stmt : adopted_init) {
            out->push_back(std::move(stmt));
        }
    } else if (reference) {
        if (bound_init) {
            bound_init->range = var.declarator.range;
            ok = ctx_.initializers->bind_reference_to(std::move(target), type, std::move(bound_init), *out);
        } else {
            const ast::Expr* init = var.style == ast::InitStyle::Direct ? &var.args.front() : var.init.get();
            ok = init != nullptr && ctx_.initializers->bind_reference(std::move(target), type, *init, *out);
        }
    } else if (bound_init) {
        ok = ctx_.initializers->initialize_from(std::move(target), type, std::move(bound_init), *out);
    } else {
        ok = ctx_.initializers->initialize(std::move(target), type, var, !lasting, *out);
    }
    if (!ok) {
        declared->kind = SymbolKind::Poisoned;
        ctx_.statements->drop_temporaries(temps_mark);
        return false;
    }
    std::vector<BStmt> temps_cleanup = ctx_.statements->release_temporaries(temps_mark);
    if (reference && lasting && ctx_.fn->function != 0 && !temps_cleanup.empty()) {
        ctx_.report(DiagnosticFactory::declaration_not_allowed(range, "static reference to a temporary"));
        return false;
    }
    if (reference && !temps_cleanup.empty()) {
        // A temporary bound to a reference lives as long as the reference.
        BBlock nested;
        nested.cleanup = std::move(temps_cleanup);
        out->push_back(wrap(range, std::move(nested)));
        out = &std::get<BBlock>(out->back().node).statements;
    } else {
        for (auto& cleanup : temps_cleanup) {
            out->push_back(std::move(cleanup));
        }
    }

    if ((spec.is_constexpr || spec.is_constinit) && !reference) {
        compute_now(*out, first);
    }
    // A const scalar with a constant initializer is a constant expression.
    if (symbol.is_const && !reference && types.is_scalar(type) && out->size() == first + 1 &&
        std::holds_alternative<BStore>(out->back().node)) {
        if (const auto* store = std::get_if<BStore>(&out->back().node)) {
            if (auto value = ctx_.constants.integer(*store->value)) {
                if (types.kind(type) == TypeKind::Double) {
                    if (const auto* c = std::get_if<BConst>(&store->value->node)) {
                        declared->constant = c->bits;
                    }
                } else {
                    declared->constant = value;
                }
            }
        }
    }

    if (!reference && ctx_.initializers->needs_destruction(type)) {
        auto object = ExpressionBinder::make(type, true, range, slot);
        if (lasting) {
            std::vector<BStmt> cleanup;
            ctx_.initializers->destroy(std::move(object), type, cleanup);
            destroy_at_exit(std::move(cleanup), range, *out);
        } else {
            BBlock nested;
            ctx_.initializers->destroy(std::move(object), type, nested.cleanup);
            out->push_back(wrap(range, std::move(nested)));
            out = &std::get<BBlock>(out->back().node).statements;
        }
    }
    if (!var.declarator.bindings.empty()) {
        return bind_structured(*declared, var, range, *out);
    }
    return true;
}

void DeclarationBinder::destroy_at_exit(std::vector<BStmt> cleanup, SourceRange range, std::vector<BStmt>& out) {
    for (BStmt& statement : cleanup) {
        statement.library = ctx_.library_depth > 0;
    }
    out.push_back(wrap(range, BAtExit{static_cast<std::uint32_t>(exits_.size())}));
    exits_.push_back(std::move(cleanup));
}

std::vector<BStmt> DeclarationBinder::global_cleanup() {
    std::vector<BStmt> all;
    if (!exits_vary_) {  // the last one constructed is the last one bound
        for (auto it = exits_.rbegin(); it != exits_.rend(); ++it) {
            std::ranges::move(*it, std::back_inserter(all));
        }
        return all;
    }
    // while (last != 0) { if (last == 2) { last = before_2; object_2.~Two(); } if (last == 1) { ... } }
    const SourceRange none;
    const std::uint32_t last = ctx_.program.global_cells;
    ctx_.program.exit_order = last;
    ctx_.program.global_cells += 1 + static_cast<std::uint32_t>(exits_.size());
    const auto read = [&](std::uint32_t cell) { return ctx_.expressions->to_rvalue(global_cell(cell)); };
    const auto compare = [&](BinOp op, std::size_t object) {
        auto number = ExpressionBinder::make(TypeTable::kInt, false, none, BConst{static_cast<std::int64_t>(object)});
        return std::move(*ExpressionBinder::make(TypeTable::kBool, false, none,
                                                 BBinary{op, ScalarKind::Int32, read(last), std::move(number), 1}));
    };
    BBlock body;
    for (std::size_t object = exits_.size(); object > 0; --object) {
        BBlock end;
        end.statements.push_back(
            wrap(none, BStore{global_cell(last), read(last + static_cast<std::uint32_t>(object))}));
        std::ranges::move(exits_[object - 1], std::back_inserter(end.statements));
        BIf is_last{compare(BinOp::Eq, object), std::make_unique<BStmt>(wrap(none, std::move(end))), nullptr, {}};
        body.statements.push_back(wrap(none, std::move(is_last)));
    }
    BLoop loop;
    loop.condition = compare(BinOp::Ne, 0);
    loop.body = std::make_unique<BStmt>(wrap(none, std::move(body)));
    all.push_back(wrap(none, std::move(loop)));
    all.back().library = true;
    return all;
}

BExprPtr DeclarationBinder::global_cell(std::uint32_t offset, TypeRef type, std::uint32_t cells) {
    BVar slot;
    slot.offset = offset;
    slot.global = true;
    slot.cells = cells;
    return ExpressionBinder::make(type, true, SourceRange{}, slot);
}

bool DeclarationBinder::varies(const BExpr& expr) const {
    return std::visit(
        detail::Overloaded{
            [&](const BCall& c) {
                return !c.indirect && (!ctx_.functions[c.function].is_constexpr ||
                                       std::ranges::any_of(c.args, [&](const BExprPtr& arg) { return varies(*arg); }));
            },
            [&](const BHostCall&) { return true; },
            [&](const BLoad& load) {
                const auto* const variable = std::get_if<BVar>(&load.lvalue->node);
                return variable != nullptr && !load.lvalue->is_const && !variable->reference;
            },
            [&](const BConvert& c) { return varies(*c.operand); },
            [&](const BUnary& u) { return varies(*u.operand); },
            [&](const BBinary& b) { return varies(*b.lhs) || varies(*b.rhs); },
            [&](const BLogical& l) {  // the second side counts if the first one leads to it
                const auto first = ctx_.constants.integer(*l.lhs);
                return first.has_value() ? (*first != 0) == l.is_and && varies(*l.rhs) : varies(*l.lhs);
            },
            [&](const BConditional& c) {  // and only the side that is chosen
                const auto chosen = ctx_.constants.integer(*c.condition);
                return chosen.has_value() ? varies(*chosen != 0 ? *c.then_expr : *c.else_expr) : varies(*c.condition);
            },
            [](const auto&) { return false; },
        },
        expr.node);
}

void DeclarationBinder::compute_now(std::vector<BStmt>& statements, std::size_t first) {
    for (std::size_t i = first; i < statements.size(); ++i) {
        auto* const store = std::get_if<BStore>(&statements[i].node);
        if (store == nullptr) {
            continue;
        }
        const SourceRange range = store->value->range;
        if (varies(*store->value)) {
            ctx_.report(DiagnosticFactory::not_constant(range));
        } else if (const auto value = ctx_.constants.eval(*store->value)) {
            store->value = ExpressionBinder::constant(store->value->type, *value, range);
        }
    }
}

void DeclarationBinder::initialize_once(std::vector<BStmt> statements, SourceRange range, std::vector<BStmt>& out) {
    const auto constant = [&](const BStmt& s) {
        const auto* const store = std::get_if<BStore>(&s.node);
        return std::holds_alternative<BZero>(s.node) ||
               (store != nullptr && (std::holds_alternative<BConst>(store->value->node) ||
                                     ctx_.constants.integer(*store->value).has_value()));
    };
    if (std::ranges::all_of(statements, constant)) {  // done before the program starts
        for (BStmt& statement : statements) {
            statement.library = true;
            before_script_.push_back(std::move(statement));
        }
        return;
    }
    exits_vary_ = exits_vary_ || std::ranges::any_of(statements, [](const BStmt& s) {
                      return std::holds_alternative<BAtExit>(s.node);
                  });
    BBlock body;
    body.statements = std::move(statements);
    BStmt once = wrap(range, BOnce{ctx_.program.global_cells++, std::make_unique<BStmt>(wrap(range, std::move(body)))});
    if (!ctx_.program.threads) {
        out.push_back(std::move(once));
        return;
    }
    // Only one thread initializes it, and the others wait: what a std::mutex does.
    const std::uint32_t mutex = ctx_.program.global_cells;
    ctx_.program.global_cells += 2;
    const auto call = [&](Intrinsic which, std::initializer_list<std::int64_t> numbers) {
        std::vector<BExprPtr> args;
        args.push_back(ExpressionBinder::make(ctx_.types.pointer_to(TypeTable::kLong), false, range,
                                              BAddressOf{global_cell(mutex, TypeTable::kLong, 2)}));
        for (const std::int64_t number : numbers) {
            args.push_back(ExpressionBinder::make(TypeTable::kLong, false, range, BConst{number}));
        }
        const Callee callee{.id = static_cast<std::uint32_t>(which), .intrinsic = true};
        BStmt statement =
            wrap(range, BExprStmt{std::move(*ctx_.expressions->make_call(callee, std::move(args), range))});
        statement.library = true;
        return statement;
    };
    BBlock guarded;
    guarded.statements.push_back(call(Intrinsic::Lock, {0, -1}));
    guarded.statements.push_back(std::move(once));
    guarded.cleanup.push_back(call(Intrinsic::Unlock, {0}));
    out.push_back(wrap(range, std::move(guarded)));
}

std::optional<ResolvedType> DeclarationBinder::deduce_class(const ast::TypeSpec& spec, const ast::VarDeclarator& var) {
    const auto* list = var.init ? std::get_if<ast::InitList>(&var.init->node) : nullptr;
    std::vector<const ast::Expr*> written;
    if (list != nullptr) {
        for (const ast::Expr& e : list->elements) {
            written.push_back(&e);
        }
    } else if (var.init) {
        written.push_back(var.init.get());
    }
    for (const ast::Expr& e : var.args) {
        written.push_back(&e);
    }
    return deduce_class(spec, written, list != nullptr);
}

std::optional<ResolvedType> DeclarationBinder::deduce_class(const ast::TypeSpec& spec,
                                                            const std::vector<const ast::Expr*>& written, bool braced) {
    if (!ctx_.features.allow(Feature::ClassTemplateDeduction, spec.range)) {
        return std::nullopt;
    }
    // Bound only for their types: the object binds them again once it has its own.
    const std::size_t temps_mark = ctx_.fn->temporaries.size();
    std::vector<BExprPtr> args;
    args.reserve(written.size());
    const bool deducing = std::exchange(ctx_.fn->deducing, true);
    for (const ast::Expr* e : written) {
        args.push_back(ctx_.expressions->bind(*e));
    }
    ctx_.fn->deducing = deducing;
    if (std::ranges::any_of(args, [](const BExprPtr& arg) { return arg == nullptr; })) {
        return std::nullopt;
    }
    const auto type = ctx_.templates->deduce_class(spec, args, braced);
    ctx_.statements->drop_temporaries(temps_mark);
    if (!type) {
        return std::nullopt;
    }
    ResolvedType out;
    out.type = *type;
    out.is_const = spec.is_const;
    return out;
}

// =============================================================================
// Functions
// =============================================================================

bool DeclarationBinder::bind_structured(const Symbol& whole, const ast::VarDeclarator& var, SourceRange range,
                                        std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    const auto& names = var.declarator.bindings;
    auto object = [&]() { return ctx_.expressions->variable(whole, "", range); };
    std::vector<BExprPtr> parts;
    const TypeRef type = whole.type;
    if (types.is_array(type)) {
        const TypeInfo array = types.info(type);
        if (array.count != names.size()) {
            ctx_.report(DiagnosticFactory::too_many_initializers(var.declarator.range, array.count, names.size()));
            return false;
        }
        for (std::uint32_t i = 0; i < array.count; ++i) {
            BIndex idx;
            idx.base = object();
            idx.index = ExpressionBinder::constant(TypeTable::kLong, i, range);
            idx.elem_cells = types.cells(array.target);
            idx.bound = array.count;
            auto e = ExpressionBinder::make(array.target, true, range, std::move(idx));
            e->is_const = whole.is_const;
            parts.push_back(std::move(e));
        }
    } else if (types.is_record(type) && types.record(type).bases.empty()) {
        // A std::tuple's unused elements (__tuple_none) are not bound.
        std::vector<FieldInfo> fields;
        for (const FieldInfo& f : types.record(type).fields) {
            if (!(types.is_record(f.type) && types.record(f.type).name == "__tuple_none")) {
                fields.push_back(f);
            }
        }
        if (fields.size() != names.size()) {
            ctx_.report(DiagnosticFactory::too_many_initializers(var.declarator.range, fields.size(), names.size()));
            return false;
        }
        for (const FieldInfo& f : fields) {
            BMember m;
            m.base = object();
            m.offset = f.offset;
            m.cells = types.cells(f.type);
            auto e = ExpressionBinder::make(f.type, true, range, std::move(m));
            e->is_const = (whole.is_const && !f.is_mutable) || f.is_const;
            parts.push_back(f.deref ? ctx_.expressions->referred(std::move(e)) : std::move(e));
        }
    } else {
        ctx_.report(DiagnosticFactory::cannot_convert(var.declarator.range, types.name(type), "[...]"));
        return false;
    }
    for (std::size_t i = 0; i < names.size(); ++i) {
        const TypeRef part_type = parts[i]->type;
        const bool is_const = parts[i]->is_const;
        Symbol s;
        s.kind = SymbolKind::Variable;
        s.range = var.declarator.range;
        s.type = part_type;
        s.is_const = is_const;
        s.reference = true;
        s.global = whole.global;
        if (s.global) {
            s.offset = ctx_.program.global_cells++;
        } else {
            s.offset = ctx_.allocate_local(1);
        }
        BVar slot;
        slot.offset = s.offset;
        slot.global = s.global;
        const TypeRef pointer = types.pointer_to(part_type, is_const);
        out.push_back(
            wrap(range, BStore{ExpressionBinder::make(pointer, true, range, slot),
                               ExpressionBinder::make(pointer, false, range, BAddressOf{std::move(parts[i])})}));
        if (ctx_.symbols.current().add(names[i], s) == nullptr) {
            ctx_.report(DiagnosticFactory::redefinition(var.declarator.range, names[i]));
            return false;
        }
        if (!s.global) {
            ctx_.program.functions[ctx_.fn->function].locals.push_back(
                LocalDebug{names[i], s.offset, part_type, true,
                           SourceRange{var.declarator.range.begin, ctx_.symbols.current().end()}});
        }
    }
    return true;
}

std::optional<TypeRef> DeclarationBinder::bind_lambda(const ast::LambdaExpr& lambda,
                                                      const std::vector<Capture>& captures, SourceRange range) {
    TypeTable& types = ctx_.types;
    RecordInfo info;
    info.name = "lambda at " + std::to_string(range.begin.line) + ":" + std::to_string(range.begin.column);
    info.range = range;
    info.home = &ctx_.symbols.enclosing_namespace();
    info.enclosing = ctx_.class_around();
    info.friend_of = ctx_.functions[ctx_.fn->function].friend_of;
    const TypeRef type = types.add_record(std::move(info));
    const std::uint32_t record = types.info(type).decl;
    for (const Capture& c : captures) {
        FieldInfo f;
        f.name = c.name;
        f.type = c.by_reference ? types.pointer_to(c.type, c.is_const) : c.type;
        f.deref = c.by_reference;
        f.range = range;
        types.record_at(record).fields.push_back(std::move(f));
    }
    const auto complete = [&] {
        layout_record(record);
        const auto destructor = declare_destructor(record, "lambda", range);  // it ends what was captured by copy
        types.record_at(record).complete = true;
        build_dispatch(record);
        declare_copies(record);
        if (destructor) {
            define_body(*destructor, nullptr);
        }
    };

    const ast::FunctionDecl& decl = *lambda.function;
    const auto autos = std::count_if(decl.params.begin(), decl.params.end(),
                                     [](const ast::Param& p) { return p.type.name == "auto"; });
    if (autos > 0 || !decl.template_params.empty()) {
        // A generic lambda: its call operator is a member function template.
        complete();
        ctx_.templates->declare_generic_lambda(record, decl, static_cast<std::size_t>(autos), ctx_.symbols.lasting(),
                                               !lambda.is_mutable, !lambda.has_return_type);
        return type;
    }
    auto sig = resolve_signature(decl, false, !lambda.has_return_type);
    if (!sig) {
        return std::nullopt;
    }
    FunctionInfo fn;
    fn.name = "operator()";
    fn.display = types.record_at(record).name;
    fn.return_type = sig->return_type;
    fn.params = std::move(sig->params);
    fn.range = range;
    fn.decl = &decl;
    fn.record = record;
    fn.is_const = !lambda.is_mutable;
    const std::uint32_t id = add_function(std::move(fn));
    types.record_at(record).methods["operator()"].push_back(id);
    complete();

    // The body sees the namespaces and the types around it, and its captures (as
    // members), not the enclosing function's other variables.
    auto previous = ctx_.symbols.isolate(ctx_.symbols.lasting());
    deduce_next_ = !lambda.has_return_type;
    define_body(id, &decl);
    ctx_.symbols.restore(std::move(previous));
    return type;
}

TypeRef DeclarationBinder::member_pointer(std::uint32_t function, SourceRange range) {
    const auto [known, added] = member_pointers_.try_emplace(function, TypeTable::kError);
    if (added) {
        TypeTable& types = ctx_.types;
        const FunctionInfo& target = ctx_.functions[function];
        RecordInfo info;
        info.name = types.name(target.return_type) + " (" + types.record_at(target.record.value_or(0)).name + "::*)(";
        for (const ParamInfo& p : target.params) {
            info.name += (&p == &target.params.front() ? "" : ", ") + types.name(p.type);
        }
        info.name += target.is_const ? ") const" : ")";
        info.range = range;
        info.home = &ctx_.symbols.enclosing_namespace();
        info.library = true;
        info.member_function = function;
        known->second = types.add_record(std::move(info));
        const std::uint32_t record = types.info(known->second).decl;
        layout_record(record);
        types.record_at(record).complete = true;
        build_dispatch(record);
        declare_copies(record);
    }
    return known->second;
}

std::uint32_t DeclarationBinder::add_function(FunctionInfo info) {
    const auto id = static_cast<std::uint32_t>(ctx_.functions.size());
    info.library = ctx_.library_depth > 0;
    if (info.decl != nullptr) {
        info.attributes = info.decl->attributes;
    }
    BoundFunction bound;
    bound.name = info.display;
    bound.range = info.range;
    bound.record = info.record;
    bound.has_this = info.record && !info.is_static;
    bound.library = info.library;
    ctx_.functions.push_back(std::move(info));
    ctx_.program.functions.push_back(std::move(bound));
    return id;
}

bool DeclarationBinder::same_params(const std::vector<ParamInfo>& a, const std::vector<ParamInfo>& b) const {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].type != b[i].type) {
            return false;
        }
    }
    return true;
}

std::optional<DeclarationBinder::Signature> DeclarationBinder::resolve_signature(
    const ast::FunctionDecl& decl, bool constructor_like, bool deduced_return,
    std::optional<std::uint32_t> outside_of) {
    const TypeTable& types = ctx_.types;
    std::optional<ClassAccess> access;  // what it returns can be a private type of the class
    if (outside_of) {
        access.emplace(ctx_, *outside_of);
    }
    Signature sig;
    // `auto f() { return 1; }` (C++14): the body decides.
    deduced_return = deduced_return || deduces_return(decl);
    sig.return_type = TypeTable::kVoid;
    if (!constructor_like && !deduced_return && !decl.trailing_return) {
        const auto type = return_type_of(decl);
        if (!type) {
            return std::nullopt;
        }
        sig.return_type = *type;
    }
    const ClassNames names(ctx_, outside_of);
    bool ok = true;
    bool seen_default = false;
    std::size_t next_auto = 0;
    for (const auto& p : decl.params) {
        if (p.is_pack) {  // outside a template: an instance has a parameter for each element
            ctx_.report(DiagnosticFactory::nothing_to_expand(p.range));
            ok = false;
            continue;
        }
        std::optional<ResolvedType> resolved;
        if (generic_autos_ != nullptr && p.type.name == "auto" && next_auto < generic_autos_->size()) {
            // A generic lambda's `auto x`, `const auto& x`: the deduced type.
            ResolvedType base;
            const TypeRef deduced = (*generic_autos_)[next_auto++];
            base.type = types.plain(deduced);
            base.is_const = p.type.is_const || types.is_const(deduced);
            resolved = ctx_.type_resolver->apply(base, p.declarator);
        } else {
            resolved = ctx_.type_resolver->resolve(p.type, p.declarator);
        }
        if (!resolved) {
            ok = false;
            continue;
        }
        if (resolved->is_auto || types.is_void(resolved->type)) {
            ctx_.report(DiagnosticFactory::unsupported_type(p.range, resolved->is_auto ? "auto" : "void"));
            ok = false;
            continue;
        }
        ParamInfo info;
        info.name = p.declarator.name;
        info.type = ctx_.type_resolver->adjust_parameter(*resolved);
        info.default_value = p.default_value.get();
        if (info.default_value != nullptr) {
            info.default_home = std::make_shared<const std::vector<Scope*>>(ctx_.symbols.lasting());
        }
        info.range = p.range;
        if (info.default_value != nullptr) {
            seen_default = true;
        } else if (seen_default) {
            ctx_.report(DiagnosticFactory::declaration_not_allowed(
                p.range, "parameter without a default after one with a default"));
            ok = false;
        }
        sig.params.push_back(std::move(info));
    }
    if (ok && !deduced_return && decl.trailing_return) {  // it can name the parameters, and the members of the class
        ctx_.symbols.push(Scope::Kind::Block);
        for (const ParamInfo& param : sig.params) {
            ctx_.expressions->declare_parameter(param.name, ResolvedType{param.type});
        }
        const bool member = ctx_.fn->record && !decl.is_static && !ctx_.fn->has_this;
        const bool const_this = std::exchange(ctx_.fn->const_this, member ? decl.is_const : ctx_.fn->const_this);
        ctx_.fn->has_this = ctx_.fn->has_this || member;
        const auto type = return_type_of(decl);
        ctx_.fn->has_this = ctx_.fn->has_this && !member;
        ctx_.fn->const_this = const_this;
        ctx_.symbols.pop();
        ok = type.has_value();
        sig.return_type = type.value_or(TypeTable::kError);
    }
    if (!ok) {
        return std::nullopt;
    }
    return sig;
}

std::optional<std::pair<std::vector<TypeRef>, TypeRef>> DeclarationBinder::signature(const ast::FunctionDecl& decl) {
    const auto sig = resolve_signature(decl, false);
    if (!sig) {
        return std::nullopt;
    }
    std::vector<TypeRef> params;
    for (const ParamInfo& param : sig->params) {
        params.push_back(param.type);
    }
    return std::pair{std::move(params), sig->return_type};
}

std::optional<TypeRef> DeclarationBinder::return_type_of(const ast::FunctionDecl& decl) {
    ast::Declarator declarator;
    for (const auto& part : decl.declarator.parts) {
        ast::DeclaratorPart copy;
        copy.kind = part.kind;
        copy.is_const = part.is_const;
        copy.range = part.range;
        declarator.parts.push_back(std::move(copy));
    }
    const auto type = ctx_.type_resolver->resolve(decl.return_type, declarator);
    if (!type) {
        return std::nullopt;
    }
    if (type->is_auto) {
        ctx_.report(DiagnosticFactory::unsupported_type(decl.return_type.range, "auto"));
        return std::nullopt;
    }
    if (ctx_.types.is_array(type->type)) {
        ctx_.report(DiagnosticFactory::declaration_not_allowed(decl.declarator.range, "function returning an array"));
        return std::nullopt;
    }
    return type->type;
}

void DeclarationBinder::bind_function(const ast::FunctionDecl& decl, SourceRange range) {
    if (decl.scope.empty()) {
        declare_function(decl, false);
        return;
    }
    Scope* const space = decl.scope_class ? nullptr : ctx_.symbols.find_namespace(decl.scope);
    if (space == nullptr || space->kind() == Scope::Kind::Class) {
        define_out_of_class(decl, range);
        return;
    }
    ctx_.symbols.enter_scope(space);  // `void farm::grow() { ... }`
    declare_function(decl, true);
    ctx_.symbols.leave_namespace();
}

void DeclarationBinder::declare_function(const ast::FunctionDecl& decl, bool known) {
    const std::string& name = decl.declarator.name;
    if (decl.is_virtual || decl.is_const || decl.is_override || decl.is_pure || decl.is_constructor) {
        ctx_.report(DiagnosticFactory::declaration_not_allowed(
            decl.declarator.range,
            decl.is_constructor ? "function without a return type" : "member specifier outside a class"));
        return;
    }
    const auto sig = resolve_signature(decl, false);
    Scope& scope = ctx_.symbols.current();
    Symbol* existing = scope.find(name);
    if (!sig) {
        if (existing == nullptr) {
            Symbol p;
            p.kind = SymbolKind::Poisoned;
            scope.add(name, p);
        }
        return;
    }
    // An ordinary function may share its name with function templates; the
    // symbol becomes an overload set that keeps them.
    if (existing != nullptr && existing->kind == SymbolKind::Template && ctx_.templates != nullptr &&
        ctx_.templates->function_templates_only(*existing)) {
        existing->kind = SymbolKind::Functions;
    }
    if (existing != nullptr && existing->kind != SymbolKind::Functions) {
        if (existing->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::redefinition(decl.declarator.range, name));
        }
        return;
    }
    if (existing != nullptr && takes_host_function(*existing, sig->params)) {
        ctx_.report(DiagnosticFactory::redefinition(decl.declarator.range, name));
        return;
    }
    auto id = find_function(scope, name, sig->params);
    if (id) {
        if (!declare_again(*id, decl, *sig)) {
            return;
        }
        if (const auto hidden = scope.hidden().find(name); hidden != scope.hidden().end()) {
            std::erase(hidden->second, *id);  // a friend that the namespace declares too: any call finds it now
        }
    } else if (known) {
        ctx_.report(DiagnosticFactory::no_member(decl.declarator.range, decl.scope.back(), name, std::nullopt));
        return;
    } else {
        id = new_function(decl, *sig);
    }
    if (existing == nullptr) {
        Symbol f;
        f.kind = SymbolKind::Functions;
        f.range = decl.declarator.range;
        scope.add(name, f);
        existing = scope.find(name);
    }
    if (const Callee callee{false, *id}; std::ranges::find(existing->functions, callee) == existing->functions.end()) {
        existing->functions.push_back(callee);
    }
    if (name == "main") {
        if (!ctx_.functions[*id].params.empty()) {
            ctx_.report(DiagnosticFactory::declaration_not_allowed(decl.declarator.range, "main with parameters"));
            return;
        }
        main_ = id;
    }
    if (decl.body && ctx_.library_depth > 0) {
        define_when_used(*id, &decl);
    } else if (decl.body) {
        define_body(*id, &decl);
    }
}

bool DeclarationBinder::takes_host_function(const Symbol& symbol, const std::vector<ParamInfo>& params) const {
    return std::ranges::any_of(symbol.functions, [&](const Callee& c) {
        if (!c.host) {
            return false;
        }
        std::vector<ParamInfo> host;
        for (const TypeRef type : ctx_.overloads->param_types(c)) {
            host.emplace_back().type = type;
        }
        return same_params(params, host);
    });
}

std::optional<std::uint32_t> DeclarationBinder::find_function(Scope& scope, const std::string& name,
                                                              const std::vector<ParamInfo>& params) const {
    std::vector<std::uint32_t> declared;
    if (const Symbol* const symbol = scope.find(name); symbol != nullptr && symbol->kind == SymbolKind::Functions) {
        for (const Callee& c : symbol->functions) {
            if (!c.host && !c.intrinsic) {
                declared.push_back(c.id);
            }
        }
    }
    if (const auto hidden = scope.hidden().find(name); hidden != scope.hidden().end()) {
        declared.insert(declared.end(), hidden->second.begin(), hidden->second.end());
    }
    for (const std::uint32_t id : declared) {
        if (same_params(ctx_.functions[id].params, params)) {
            return id;
        }
    }
    return std::nullopt;
}

bool DeclarationBinder::declare_again(std::uint32_t id, const ast::FunctionDecl& decl, const Signature& sig) {
    FunctionInfo& known = ctx_.functions[id];
    const bool defined = known.defined || (known.decl != nullptr && known.decl->body);
    if (known.return_type != sig.return_type || (defined && decl.body)) {
        ctx_.report(DiagnosticFactory::redefinition(decl.declarator.range, decl.declarator.name));
        return false;
    }
    known.attributes.nodiscard = known.attributes.nodiscard || decl.attributes.nodiscard;
    if (decl.attributes.deprecated) {
        known.attributes.deprecated = true;
        known.attributes.reason = decl.attributes.reason;
    }
    // A definition may name parameters the prototype left unnamed;
    // default arguments come from the first declaration.
    for (std::size_t i = 0; i < known.params.size(); ++i) {
        if (!defined) {
            known.params[i].name = sig.params[i].name;
        }
        if (known.params[i].default_value == nullptr) {
            known.params[i].default_value = sig.params[i].default_value;
            known.params[i].default_home = sig.params[i].default_home;
        }
    }
    return true;
}

std::uint32_t DeclarationBinder::new_function(const ast::FunctionDecl& decl, const Signature& sig) {
    FunctionInfo info;
    info.name = decl.declarator.name;
    info.display = decl.declarator.name;
    info.return_type = sig.return_type;
    info.params = sig.params;
    info.range = decl.declarator.range;
    info.decl = &decl;
    info.is_constexpr = decl.return_type.is_constexpr;
    info.is_consteval =
        decl.return_type.is_consteval && ctx_.features.allow(Feature::Consteval, decl.return_type.range);
    return add_function(std::move(info));
}

// =============================================================================
// Friends
// =============================================================================

void DeclarationBinder::declare_friends(std::uint32_t record, const ast::RecordDef& def, Bodies& bodies) {
    for (const ast::FriendDecl& f : def.friends) {
        if (f.type) {
            befriend_class(record, f);
        } else if (const auto* const fn = std::get_if<ast::FunctionDef>(&f.declaration->node)) {
            befriend_function(record, fn->decl, f.range, bodies);
        } else if (const auto* const t = std::get_if<ast::TemplateDecl>(&f.declaration->node)) {
            ctx_.templates->befriend(record, *t, f.range);
        }
    }
}

void DeclarationBinder::befriend_class(std::uint32_t record, const ast::FriendDecl& decl) {
    if (!decl.type) {
        return;
    }
    TypeTable& types = ctx_.types;
    const ast::TypeSpec& spec = *decl.type;
    if (!spec.template_args.empty()) {
        ctx_.templates->befriend_instance(record, spec);  // it may not exist yet
        return;
    }
    if (decl.declares_class && spec.scope.empty() && ctx_.symbols.lookup(spec.name) == nullptr) {
        // `friend class Barn;`: a class of the namespace, defined later.
        ast::RecordDef barn;
        barn.name = spec.name;
        barn.name_range = spec.range;
        barn.has_body = false;
        ctx_.symbols.enter_scope(&ctx_.symbols.enclosing_namespace());
        if (const auto declared = declare_record(barn, nullptr)) {
            types.record_at(*declared).enclosing.reset();
            types.record_at(*declared).friend_of.push_back(record);
        }
        ctx_.symbols.leave_namespace();
        return;
    }
    const auto resolved = ctx_.type_resolver->resolve(spec, ast::Declarator{});
    if (resolved && types.is_record(resolved->type)) {  // `friend T;` says nothing if T is an int
        types.record_at(types.info(resolved->type).decl).friend_of.push_back(record);
    }
}

void DeclarationBinder::befriend_function(std::uint32_t record, const ast::FunctionDecl& decl, SourceRange range,
                                          Bodies& bodies) {
    const std::string& name = decl.declarator.name;
    std::optional<std::uint32_t> id;
    if (!decl.scope.empty()) {  // `friend int Barn::count(const Cow& c);`, `friend int farm::count(const Cow& c);`
        Scope* const space = decl.scope_class ? nullptr : ctx_.symbols.find_namespace(decl.scope);
        if (space == nullptr || space->kind() == Scope::Kind::Class) {
            const auto owner = ctx_.type_resolver->find_class(decl.scope, decl.scope_class.get(), range);
            id = owner ? find_declared(*owner, decl, false) : std::nullopt;
        } else if (const auto sig = resolve_signature(decl, false)) {
            id = find_function(*space, name, sig->params);
            if (!id) {
                ctx_.report(DiagnosticFactory::no_member(decl.declarator.range, decl.scope.back(), name, std::nullopt));
            }
        }
        if (id) {
            ctx_.functions[*id].friend_of.push_back(record);
        }
        return;
    }
    const auto sig = resolve_signature(decl, false);
    if (!sig) {
        return;
    }
    Scope& space = ctx_.symbols.enclosing_namespace();
    id = find_function(space, name, sig->params);
    if (!id) {
        id = new_function(decl, *sig);
        space.hidden()[name].push_back(*id);
    } else if (!declare_again(*id, decl, *sig)) {
        return;
    }
    ctx_.functions[*id].friend_of.push_back(record);
    ctx_.types.record_at(record).friends.push_back(*id);
    if (decl.body) {
        ctx_.functions[*id].decl = &decl;
        ctx_.functions[*id].written_in = record;
        bodies.emplace_back(*id, &decl);
    }
}

std::optional<std::uint32_t> DeclarationBinder::instantiate_function(
    const ast::FunctionDecl& decl, std::string display, const std::function<void(std::uint32_t)>& registered) {
    auto sig = resolve_signature(decl, false);
    if (!sig) {
        return std::nullopt;
    }
    FunctionInfo info;
    info.name = decl.declarator.name;
    info.display = std::move(display);
    info.return_type = sig->return_type;
    info.params = std::move(sig->params);
    info.range = decl.declarator.range;
    info.decl = &decl;
    info.is_constexpr = decl.return_type.is_constexpr;
    info.is_consteval = decl.return_type.is_consteval;
    const std::uint32_t id = add_function(std::move(info));
    registered(id);  // before the body: recursive calls find this instance
    return id;
}

std::optional<std::uint32_t> DeclarationBinder::instantiate_method(std::uint32_t record, const ast::FunctionDecl& decl,
                                                                   std::string display,
                                                                   const std::function<void(std::uint32_t)>& registered,
                                                                   const GenericLambda* lambda) {
    generic_autos_ = lambda != nullptr ? lambda->autos : nullptr;
    auto sig = [&] {
        const ClassAccess access(ctx_, record);
        return resolve_signature(decl, decl.is_constructor, lambda != nullptr && lambda->deduce_return);
    }();
    generic_autos_ = nullptr;
    if (!sig) {
        return std::nullopt;
    }
    FunctionInfo info;
    info.name = decl.declarator.name;
    info.display = std::move(display);
    info.return_type = sig->return_type;
    info.params = std::move(sig->params);
    info.range = decl.declarator.range;
    info.decl = &decl;
    info.record = record;
    info.is_const = lambda != nullptr ? lambda->is_const : decl.is_const;
    info.is_static = decl.is_static;
    info.is_constructor = decl.is_constructor;
    info.is_explicit = decl.is_explicit;
    info.access = decl.access;
    info.is_constexpr = decl.return_type.is_constexpr;
    info.is_consteval = decl.return_type.is_consteval;
    const std::uint32_t id = add_function(std::move(info));
    registered(id);  // before the body: recursive calls find this instance
    if (decl.body && lambda != nullptr) {
        deduce_next_ = lambda->deduce_return;
        define_body(id, &decl);
    }
    return id;
}

bool DeclarationBinder::specialize_method(std::uint32_t record, const ast::FunctionDecl& decl) {
    const auto id = find_declared(record, decl, false);
    if (!id) {
        return false;
    }
    FunctionInfo& fn = ctx_.functions[*id];
    if (!fn.instance || ctx_.program.functions[*id].defined) {  // what the template makes is in use already
        ctx_.report(DiagnosticFactory::redefinition(decl.declarator.range, fn.display));
        return false;
    }
    if (!decl.body) {
        return true;
    }
    for (std::size_t i = 0; i < fn.params.size(); ++i) {
        fn.params[i].name = decl.params[i].declarator.name;
    }
    fn.instance = false;
    ctx_.bodies->drop(*id);
    define_body(*id, &decl);
    return true;
}

void DeclarationBinder::define_out_of_class(const ast::FunctionDecl& decl, SourceRange range) {
    const auto record = ctx_.type_resolver->find_class(decl.scope, decl.scope_class.get(), range);
    const auto id = record ? find_declared(*record, decl) : std::nullopt;
    if (id && (decl.body || (decl.is_defaulted && !define_default(*id)))) {
        define_body(*id, &decl);
    }
}

namespace {

/// What the compiler writes for the member function `fn` with `= default`: None for an empty body.
FunctionInfo::Implicit defaulted(const FunctionInfo& fn, const TypeTable& types) {
    using Implicit = FunctionInfo::Implicit;
    if (fn.params.size() != 1 || !types.is_reference(fn.params[0].type)) {
        return Implicit::None;
    }
    const bool move = types.is_rvalue_reference(fn.params[0].type);
    if (fn.is_constructor) {
        return move ? Implicit::MoveConstructor : Implicit::CopyConstructor;
    }
    if (fn.name == "operator=") {
        return move ? Implicit::MoveAssignment : Implicit::CopyAssignment;
    }
    if (fn.name == "operator==") {
        return Implicit::EqualityComparison;
    }
    return fn.name == "operator<=>" ? Implicit::ThreeWayComparison : Implicit::None;
}

bool compares(FunctionInfo::Implicit kind) {
    return kind == FunctionInfo::Implicit::EqualityComparison || kind == FunctionInfo::Implicit::ThreeWayComparison;
}

}  // namespace

bool DeclarationBinder::define_default(std::uint32_t id) {
    FunctionInfo& fn = ctx_.functions[id];
    fn.implicit = defaulted(fn, ctx_.types);
    if (fn.implicit == FunctionInfo::Implicit::None) {
        return false;
    }
    fn.params[0].name = "__other";
    if (compares(fn.implicit)) {
        return false;
    }
    fn.defined = true;
    defer_copy(id);
    return true;
}

std::optional<std::uint32_t> DeclarationBinder::find_declared(std::uint32_t record, const ast::FunctionDecl& decl,
                                                              bool defining) {
    const std::string& name = decl.declarator.name;
    const std::string own_name = ctx_.types.record_at(record).own_name;
    const bool ctor = name == own_name;
    const bool dtor = name == "~" + own_name;
    auto sig = resolve_signature(decl, ctor || dtor, false, record);
    if (!sig) {
        return std::nullopt;
    }
    const RecordInfo& info = ctx_.types.record_at(record);
    std::vector<std::uint32_t> candidates;
    if (ctor) {
        candidates = info.constructors;
    } else if (dtor) {
        if (info.destructor) {
            candidates.push_back(*info.destructor);
        }
    } else if (auto it = info.methods.find(name); it != info.methods.end()) {
        candidates = it->second;
    }
    for (const std::uint32_t id : candidates) {
        FunctionInfo& fn = ctx_.functions[id];
        if (!same_params(fn.params, sig->params) || fn.is_const != decl.is_const) {
            continue;
        }
        if (!defining) {
            return id;
        }
        if (fn.defined || (fn.decl != nullptr && fn.decl->body)) {
            ctx_.report(DiagnosticFactory::redefinition(decl.declarator.range, fn.display));
            return std::nullopt;
        }
        for (std::size_t i = 0; i < fn.params.size(); ++i) {
            fn.params[i].name = sig->params[i].name;
        }
        return id;
    }
    ctx_.report(DiagnosticFactory::no_member(decl.declarator.range, info.name, name,
                                             NameSuggester::closest(name, ctx_.expressions->members().names(record))));
    return std::nullopt;
}

namespace {

ast::ExprPtr own(SourceRange range, auto node) {
    auto e = std::make_unique<ast::Expr>();
    e->range = range;
    e->node = std::move(node);
    return e;
}

/// `this->name` or `__other.name`.
ast::ExprPtr member_of(bool self, const std::string& name, SourceRange range) {
    ast::MemberExpr m;
    m.base = self ? own(range, ast::ThisExpr{}) : own(range, ast::Identifier{"__other"});
    m.member = name;
    m.member_range = range;
    m.arrow = self;
    return own(range, std::move(m));
}

ast::ExprPtr binary(ast::BinaryOp op, ast::ExprPtr lhs, ast::ExprPtr rhs, SourceRange range) {
    ast::BinaryExpr b;
    b.op = op;
    b.lhs = std::move(lhs);
    b.rhs = std::move(rhs);
    return own(range, std::move(b));
}

ast::ExprPtr zero(SourceRange range) {
    ast::IntLiteral literal;
    literal.text = "0";
    return own(range, std::move(literal));
}

}  // namespace

const std::vector<ast::Stmt>* DeclarationBinder::synthesize_comparison(std::uint32_t id) {
    // C++20 [class.compare.default]: `this->m == __other.m && ...` for operator==,
    // and for operator<=> the first member comparison that is not equal, in the
    // common category (strong_ordering, or partial_ordering with a floating member).
    const FunctionInfo& info = ctx_.functions[id];
    if (!info.record) {
        return nullptr;
    }
    const RecordInfo& r = ctx_.types.record_at(*info.record);
    const SourceRange range = info.range;
    if (!r.bases.empty()) {
        ctx_.report(DiagnosticFactory::unsupported_syntax(range, "defaulted comparison of a class with bases"));
        return nullptr;
    }
    std::vector<std::string> fields;
    bool floating = false;
    for (const FieldInfo& f : r.fields) {
        fields.push_back(f.name);
        floating = floating || ctx_.types.kind(f.type) == TypeKind::Double;
    }
    ast::ExprPtr result;
    if (info.implicit == FunctionInfo::Implicit::EqualityComparison) {
        result = own(range, ast::BoolLiteral{true});
        for (auto it = fields.rbegin(); it != fields.rend(); ++it) {
            auto equal = binary(ast::BinaryOp::Eq, member_of(true, *it, range), member_of(false, *it, range), range);
            result = it == fields.rbegin()
                         ? std::move(equal)
                         : binary(ast::BinaryOp::LogicalAnd, std::move(equal), std::move(result), range);
        }
    } else {
        const auto category = [&] {
            ast::TypeDesc desc;
            desc.spec.name = floating ? "partial_ordering" : "strong_ordering";
            desc.spec.scope = {"std"};
            desc.spec.range = range;
            return desc;
        };
        const auto in_category = [&](const std::string& field) {
            ast::CastExpr cast;
            cast.kind = ast::CastKind::Functional;
            cast.type = category();
            cast.operand =
                binary(ast::BinaryOp::ThreeWay, member_of(true, field, range), member_of(false, field, range), range);
            return own(range, std::move(cast));
        };
        ast::InitList equivalent;  // `std::strong_ordering{0}`: all members equal
        equivalent.elements.push_back(std::move(*zero(range)));
        ast::CastExpr last;
        last.kind = ast::CastKind::List;
        last.type = category();
        last.operand = own(range, std::move(equivalent));
        result = own(range, std::move(last));
        for (auto it = fields.rbegin(); it != fields.rend(); ++it) {
            ast::ConditionalExpr pick;
            pick.condition = binary(ast::BinaryOp::Ne, in_category(*it), zero(range), range);
            pick.then_expr = in_category(*it);
            pick.else_expr = std::move(result);
            result = own(range, std::move(pick));
        }
    }
    ast::ReturnStmt ret;
    ret.value = std::move(result);
    ast::Stmt stmt;
    stmt.range = range;
    stmt.node = std::move(ret);
    std::vector<ast::Stmt> statements;
    statements.push_back(std::move(stmt));
    synthesized_.push_back(std::move(statements));
    return &synthesized_.back();
}

bool DeclarationBinder::deduces_return(const ast::FunctionDecl& decl) {
    const auto& parts = decl.declarator.parts;  // `auto f()`, `auto& f()`, `const auto* f()`
    return decl.return_type.name == "auto" &&
           (parts.empty() || (parts.size() == 1 && parts.front().kind != ast::DeclaratorKind::Array &&
                              parts.front().kind != ast::DeclaratorKind::Function));
}

std::vector<ParamSlot> DeclarationBinder::bind_parameters(std::uint32_t id) {
    const TypeTable& types = ctx_.types;
    const FunctionInfo& info = ctx_.functions[id];
    FunctionContext& fc = *ctx_.fn;
    std::vector<ParamSlot> params;
    // `this`, the result slot and the declared parameters. Reserving up front
    // also avoids a GCC 13 -Wstringop-overflow false positive in Release.
    params.reserve(info.params.size() + 2);
    if (info.record && !info.is_static) {
        params.push_back(ParamSlot{fc.frame.allocate(1), 1, false});  // this
    }
    if (types.is_record(info.return_type)) {
        fc.result_slot = fc.frame.allocate(1);
        params.push_back(ParamSlot{*fc.result_slot, 1, false});
    }
    const auto param_infos = info.params;  // copy: binding may add functions
    for (const ParamInfo& p : param_infos) {
        // Records passed by value arrive as a pointer to a copy the caller
        // made (and destroys): the parameter refers to that copy.
        const bool by_value_record = types.is_record(p.type);
        const bool reference = types.is_reference(p.type) || by_value_record;
        const TypeRef object = types.is_reference(p.type) ? types.info(p.type).target : p.type;
        const std::uint32_t cells = reference ? 1 : std::max<std::uint32_t>(1, types.cells(p.type));
        const std::uint32_t offset = fc.frame.allocate(cells);
        params.push_back(ParamSlot{offset, cells, false});
        if (p.name.empty()) {
            continue;
        }
        Symbol s;
        s.kind = SymbolKind::Variable;
        s.range = p.range;
        s.type = object;
        s.reference = reference;
        s.rvalue_reference = types.is_rvalue_reference(p.type);
        s.copied = by_value_record;
        s.is_const = types.is_reference(p.type) ? types.info(p.type).target_const : false;
        s.offset = offset;
        if (ctx_.symbols.current().add(p.name, s) == nullptr) {
            ctx_.report(DiagnosticFactory::redefinition(p.range, p.name));
        }
        ctx_.program.functions[id].locals.push_back(
            LocalDebug{p.name, offset, object, reference, SourceRange{p.range.begin, ctx_.symbols.current().end()}});
    }
    return params;
}

void DeclarationBinder::bind_members_part(const FunctionInfo& info, const ast::FunctionDecl* decl,
                                          std::vector<BStmt>*& out) {
    const TypeTable& types = ctx_.types;
    if (info.implicit == FunctionInfo::Implicit::DefaultConstructor && info.record &&
        !types.record_at(*info.record).user_constructors) {
        const TypeRef type = types.record_type(*info.record);
        if (auto self = ctx_.expressions->this_object(SourceRange{})) {
            ctx_.initializers->default_initialize(std::move(self), type, false, SourceRange{}, *out);
        }
        for (auto& cleanup : ctx_.statements->release_temporaries(0)) {
            out->push_back(std::move(cleanup));
        }
    } else if ((info.implicit == FunctionInfo::Implicit::CopyConstructor ||
                info.implicit == FunctionInfo::Implicit::MoveConstructor ||
                info.implicit == FunctionInfo::Implicit::CopyAssignment ||
                info.implicit == FunctionInfo::Implicit::MoveAssignment) &&
               info.record) {
        const bool move = info.implicit == FunctionInfo::Implicit::MoveConstructor ||
                          info.implicit == FunctionInfo::Implicit::MoveAssignment;
        Symbol* other_symbol = ctx_.symbols.current().find("__other");
        auto other = ctx_.expressions->variable(*other_symbol, "__other", info.range);
        if (info.is_constructor) {
            ctx_.initializers->copy_members(*info.record, std::move(other), move, *out);
        } else {
            ctx_.initializers->assign_members(*info.record, std::move(other), move, *out);
            BReturn r;
            auto self = ctx_.expressions->this_pointer(info.range);
            r.value = std::move(*self);
            out->push_back(wrap(info.range, std::move(r)));
        }
    } else if (info.inherited && info.record) {
        InitializerBinder::Inherited inherited{*info.inherited, {}};
        for (const ParamInfo& param : info.params) {
            auto argument =
                ctx_.expressions->variable(*ctx_.symbols.current().find(param.name), param.name, info.range);
            argument->expiring = types.is_record(param.type) || types.is_rvalue_reference(param.type);
            inherited.args.push_back(std::move(argument));
        }
        ctx_.initializers->construct_members(*info.record, nullptr, out, &inherited);
    } else if (info.is_constructor && info.record) {
        ctx_.initializers->construct_members(*info.record, decl, out);
    } else if (info.is_destructor && info.record) {
        // The derived class's destructor has finished: the object is of this
        // class again, and virtual calls reach its overriders ([class.cdtor]).
        // Not with virtual bases, whose place depends on the complete object.
        const RecordInfo& r = types.record_at(*info.record);
        if (r.has_header && r.virtual_base_offsets.empty()) {
            if (auto self = ctx_.expressions->this_object(info.range)) {
                out->push_back(wrap(info.range, BInitHeaders{std::move(self), *info.record, true}));
            }
        }
    }
}

void DeclarationBinder::check_returns(const FunctionInfo& info, bool failed, std::vector<BStmt>& out) {
    bool returns = false;
    for (const auto& s : out) {
        returns = returns || StatementBinder::always_returns(s);
    }
    if (!returns) {
        if (info.name == "main" && !info.record) {
            BReturn r;
            r.value = std::move(*ExpressionBinder::constant(info.return_type, 0, info.range));
            out.push_back(wrap(info.range, std::move(r)));
        } else if (!failed) {
            ctx_.report(DiagnosticFactory::missing_return(info.range, info.display));
        }
    }
}

void DeclarationBinder::define_when_used(std::uint32_t id, const ast::FunctionDecl* decl) {
    ctx_.functions[id].return_pending = decl != nullptr && deduces_return(*decl);
    ctx_.bodies->defer(id, [this, id, decl, home = ctx_.symbols.lasting()](const PendingBodies::Site& site) {
        const LibraryScope library(ctx_, site.range, site.library_entry, site.user);
        auto previous = ctx_.symbols.isolate(home);
        define_body(id, decl);
        ctx_.symbols.restore(std::move(previous));
    });
}

void DeclarationBinder::define_body(std::uint32_t id, const ast::FunctionDecl* decl) {
    const Nesting nesting(ctx_, 2);
    // It is code that runs, also if what needs it now is the type of an expression that does not.
    const int unevaluated = std::exchange(ctx_.unevaluated, 0);
    const TypeTable& types = ctx_.types;
    FunctionInfo& info = ctx_.functions[id];
    info.defined = true;
    info.return_pending = false;
    if (decl != nullptr) {
        info.decl = decl;
    }

    FunctionContext fc;
    fc.function = id;
    fc.return_type = info.return_type;
    fc.record = info.record;
    fc.const_this = info.is_const;
    fc.has_this = !info.is_static;
    fc.trial = ctx_.sink.muted();
    fc.deduce_return = deduce_next_ || (decl != nullptr && deduces_return(*decl) &&
                                        info.implicit != FunctionInfo::Implicit::ThreeWayComparison);
    deduce_next_ = false;
    FunctionContext* previous = ctx_.fn;
    ctx_.fn = &fc;
    // The names of its class, or of the one that a friend is written in.
    std::optional<ClassNames> names(std::in_place, ctx_, info.record ? info.record : info.written_in);
    ctx_.symbols.push(Scope::Kind::Function, decl != nullptr ? decl->range.end : info.range.end);

    std::vector<ParamSlot> params = bind_parameters(id);
    const bool deduces = fc.deduce_return;
    BBlock body;
    std::vector<BStmt>* out = &body.statements;
    bind_members_part(info, decl, out);
    const std::size_t errors_before = ctx_.sink.errors();
    if (info.implicit == FunctionInfo::Implicit::EqualityComparison ||
        info.implicit == FunctionInfo::Implicit::ThreeWayComparison) {
        if (const auto* statements = synthesize_comparison(id)) {
            ctx_.statements->bind_statements(*statements, *out);
        }
    } else if (decl != nullptr && decl->body) {
        if (const auto* block = std::get_if<ast::Block>(&decl->body->node)) {
            ctx_.statements->bind_statements(block->statements, *out);
        }
    }
    // A `return` whose value had an error was dropped: not a missing return.
    const bool body_failed = ctx_.sink.errors() != errors_before;
    info.return_unknown = fc.undeduced || (deduces && !fc.deduced && body_failed);
    if (info.is_destructor && info.record) {
        ctx_.initializers->destroy_members(*info.record, body.cleanup);
    }

    if (!types.is_void(info.return_type)) {
        check_returns(info, body_failed, body.statements);
    }

    ctx_.symbols.pop();
    names.reset();
    ctx_.fn = previous;
    ctx_.unevaluated = unevaluated;

    if (deduces && fc.result_slot) {
        // It turned out to return a record: the caller says where, after `this`.
        const bool has_this = info.record && !info.is_static;
        params.insert(params.begin() + (has_this ? 1 : 0), ParamSlot{*fc.result_slot, 1, false});
    }

    BoundFunction& bound = ctx_.program.functions[id];
    bound.params = std::move(params);
    bound.frame_cells = fc.frame.size();
    bound.released = std::move(fc.released);
    bound.returns_value = !types.is_void(info.return_type) && !types.is_record(info.return_type);
    bound.defined = true;
    bound.body = std::move(body);
}

// =============================================================================
// Static data members
// =============================================================================

template <class F>
bool DeclarationBinder::before_script(F bind) {
    FunctionContext own;
    own.frame = ctx_.script->frame;  // after the cells that the script uses
    std::vector<BStmt> statements;
    FunctionContext* const previous = std::exchange(ctx_.fn, &own);
    const bool ok = bind(statements);
    ctx_.fn = previous;
    if (own.frame.size() > ctx_.script->frame.size()) {
        ctx_.script->frame = own.frame;
    }
    ctx_.script->released.insert(ctx_.script->released.end(), own.released.begin(), own.released.end());
    for (BStmt& statement : statements) {
        statement.library = ctx_.library_depth > 0;
    }
    before_script_.insert(before_script_.end(), std::make_move_iterator(statements.begin()),
                          std::make_move_iterator(statements.end()));
    return ok;
}

bool DeclarationBinder::declare_static_member(std::uint32_t record, const ast::FieldDecl& field,
                                              const ast::VarDeclarator& var, std::vector<BStmt>* out, bool instance) {
    const SourceRange range = var.declarator.range;
    if (out == nullptr) {
        return before_script([&](std::vector<BStmt>& statements) {
            return declare_static_member(record, field, var, &statements, true);
        });
    }
    if (ctx_.fn == nullptr || ctx_.fn->function != 0 || !ctx_.symbols.at_global_scope()) {
        ctx_.report(DiagnosticFactory::declaration_not_allowed(range, "static data member of a local class"));
        return false;
    }
    // Only constants and inline variables may be initialized inside the class.
    const bool has_init = var.style != ast::InitStyle::None;
    if (has_init && !field.type.is_inline && !field.type.is_constexpr && !field.type.is_const) {
        ctx_.report(
            DiagnosticFactory::declaration_not_allowed(range, "in-class initializer of a non-const static member"));
        return false;
    }
    const InsideClass inside(ctx_, record);
    const std::string display = ctx_.types.record_at(record).name + "::" + var.declarator.name;
    Symbol* declared = nullptr;
    if (!has_init) {
        declared = reserve_static_member(record, field, var, *out);
    } else {
        const std::size_t globals_before = ctx_.program.globals.size();
        if (declare_variable(field.type, var, range, out, nullptr)) {
            declared = ctx_.types.record_at(record).statics->find(var.declarator.name);
            if (ctx_.program.globals.size() > globals_before) {
                ctx_.program.globals[globals_before].name = display;
            }
        }
    }
    if (declared == nullptr) {
        return false;
    }
    declared->member_of = record;
    declared->member_access = static_cast<std::uint8_t>(field.access);
    // Objects of class type are built by the definition outside the class (`Clock Game::clock(60);`).
    statics_[declared] = StaticMember{
        record, display, range, has_init, !has_init && ctx_.types.is_record(declared->type), instance, false};
    return true;
}

Symbol* DeclarationBinder::reserve_static_member(std::uint32_t record, const ast::FieldDecl& field,
                                                 const ast::VarDeclarator& var, std::vector<BStmt>& out) {
    const TypeTable& types = ctx_.types;
    const SourceRange range = var.declarator.range;
    const auto resolved = ctx_.type_resolver->resolve(field.type, var.declarator);
    if (!resolved) {
        return nullptr;
    }
    const TypeRef type = resolved->type;
    if (resolved->is_auto || types.is_void(type) || types.is_reference(type) ||
        (types.is_array(type) && types.info(type).count == 0)) {
        ctx_.report(DiagnosticFactory::declaration_not_allowed(range, "this kind of static data member"));
        return nullptr;
    }
    if (types.is_record(type) && !types.record(type).complete) {
        ctx_.report(DiagnosticFactory::unknown_type(range, types.name(type), std::nullopt));
        return nullptr;
    }
    const std::uint32_t cells = std::max<std::uint32_t>(1, types.cells(type));
    Symbol symbol;
    symbol.kind = SymbolKind::Variable;
    symbol.range = range;
    symbol.global = true;
    symbol.type = type;
    symbol.is_const = resolved->is_const;
    symbol.offset = ctx_.program.global_cells;
    ctx_.program.global_cells += cells;
    const std::string display = types.record_at(record).name + "::" + var.declarator.name;
    Symbol* const declared = types.record_at(record).statics->add(var.declarator.name, symbol);
    if (declared == nullptr) {
        ctx_.report(DiagnosticFactory::redefinition(range, display));
        return nullptr;
    }
    ctx_.program.globals.push_back(GlobalDebug{display, symbol.offset, type, ctx_.library_depth > 0});
    if (!types.is_record(type)) {  // static storage starts zeroed
        BVar slot;
        slot.offset = symbol.offset;
        slot.global = true;
        slot.cells = cells;
        out.push_back(wrap(range, BZero{ExpressionBinder::make(type, true, range, slot), cells}));
    }
    return declared;
}

bool DeclarationBinder::define_static_member(const ast::TypeSpec& spec, const ast::VarDeclarator& var,
                                             SourceRange range, std::vector<BStmt>*& out) {
    const ast::Declarator& declarator = var.declarator;
    const auto record = ctx_.type_resolver->find_class(declarator.scope, declarator.scope_class.get(), range);
    if (!record) {
        return false;
    }
    Symbol* const member = ctx_.types.record_at(*record).statics->find(declarator.name);
    if (member == nullptr || !statics_.contains(member)) {
        ctx_.report(DiagnosticFactory::unknown_identifier(
            declarator.range, ctx_.types.record_at(*record).name + "::" + declarator.name, std::nullopt));
        return false;
    }
    if (ctx_.fn == nullptr || ctx_.fn->function != 0 || !ctx_.symbols.at_global_scope()) {
        ctx_.report(DiagnosticFactory::declaration_not_allowed(range, "static member definition inside a function"));
        return false;
    }
    return initialize_static_member(*member, spec, var, *out);
}

void DeclarationBinder::define_template_static(std::uint32_t record, const ast::TypeSpec& spec,
                                               const ast::VarDeclarator& var) {
    Symbol* const member = ctx_.types.record_at(record).statics->find(var.declarator.name);
    if (member == nullptr || !statics_.contains(member)) {
        ctx_.report(DiagnosticFactory::no_member(var.declarator.range, ctx_.types.record_at(record).name,
                                                 var.declarator.name, std::nullopt));
        return;
    }
    if (statics_.at(member).specialized) {
        return;
    }
    before_script(
        [&](std::vector<BStmt>& statements) { return initialize_static_member(*member, spec, var, statements); });
    statics_.at(member).by_template = true;
}

bool DeclarationBinder::specialize_static(std::uint32_t record, const ast::TypeSpec& spec,
                                          const ast::VarDeclarator& var) {
    Symbol* const member = ctx_.types.record_at(record).statics->find(var.declarator.name);
    if (member == nullptr || !statics_.contains(member)) {
        ctx_.report(DiagnosticFactory::no_member(var.declarator.range, ctx_.types.record_at(record).name,
                                                 var.declarator.name, std::nullopt));
        return false;
    }
    StaticMember& info = statics_.at(member);
    if (info.by_template && !info.specialized && !info.needs_construction) {
        info.defined = false;  // the value of the template is not for this one
    }
    info.specialized = true;
    return before_script(
        [&](std::vector<BStmt>& statements) { return initialize_static_member(*member, spec, var, statements); });
}

Symbol DeclarationBinder::template_variable(const ast::DeclStmt& decl, const std::string& name) {
    ast::VarDeclarator var = decl.vars.front();
    var.declarator.name = name;  // in its value, `depth<T>` is the template
    var.declarator.scope.clear();
    const bool ok = before_script([&](std::vector<BStmt>& statements) {
        std::vector<BStmt>* out = &statements;
        if (declare_object(decl.type, var, var.declarator.range, out, nullptr, true)) {
            return true;
        }
        statements.clear();
        return false;
    });
    if (const Symbol* const made = ok ? ctx_.symbols.current().find(name) : nullptr) {
        return *made;
    }
    Symbol wrong;
    wrong.kind = SymbolKind::Poisoned;
    return wrong;
}

bool DeclarationBinder::initialize_static_member(Symbol& member, const ast::TypeSpec& spec,
                                                 const ast::VarDeclarator& var, std::vector<BStmt>& out) {
    const TypeTable& types = ctx_.types;
    const SourceRange range = var.declarator.range;
    StaticMember& info = statics_.at(&member);
    if (info.defined) {
        ctx_.report(DiagnosticFactory::redefinition(range, info.display));
        return false;
    }
    const ClassAccess access(ctx_, info.record);
    auto resolved = ctx_.type_resolver->resolve_spec(spec);  // written before the class is named
    const ClassNames names(ctx_, info.record);
    resolved = resolved ? ctx_.type_resolver->apply(*resolved, var.declarator) : std::nullopt;
    if (!resolved) {
        return false;
    }
    if (resolved->type != member.type || resolved->is_const != member.is_const) {
        ctx_.report(DiagnosticFactory::cannot_convert(range, types.name(resolved->type), types.name(member.type)));
        return false;
    }
    info.defined = true;
    const TypeRef type = member.type;
    BVar slot;
    slot.offset = member.offset;
    slot.global = true;
    slot.cells = std::max<std::uint32_t>(1, types.cells(type));
    slot.name = info.display;
    const std::size_t temps_mark = ctx_.fn->temporaries.size();
    const std::size_t first = out.size();
    // Without an initializer it is already zero, like every static object.
    const bool ok =
        (var.style == ast::InitStyle::None && !info.needs_construction) ||
        ctx_.initializers->initialize(ExpressionBinder::make(type, true, range, slot), type, var, false, out);
    if (!ok) {
        ctx_.statements->drop_temporaries(temps_mark);
        return false;
    }
    for (auto& cleanup : ctx_.statements->release_temporaries(temps_mark)) {
        out.push_back(std::move(cleanup));
    }
    if (spec.is_constexpr || spec.is_constinit) {
        compute_now(out, first);
    }
    // `const int Limits::max = 10;` is a constant expression afterwards.
    if (member.is_const && types.is_scalar(type) && types.kind(type) != TypeKind::Double && out.size() == first + 1) {
        if (const auto* store = std::get_if<BStore>(&out.back().node)) {
            member.constant = ctx_.constants.integer(*store->value);
        }
    }
    if (info.needs_construction && ctx_.initializers->needs_destruction(type)) {
        std::vector<BStmt> cleanup;
        ctx_.initializers->destroy(ExpressionBinder::make(type, true, range, slot), type, cleanup);
        destroy_at_exit(std::move(cleanup), range, out);
    }
    return true;
}

// =============================================================================
// Records
// =============================================================================

bool DeclarationBinder::overrides(std::uint32_t candidate, std::uint32_t function) const {
    const FunctionInfo& a = ctx_.functions[candidate];
    const FunctionInfo& b = ctx_.functions[function];
    if (a.is_destructor && b.is_destructor) {
        return true;
    }
    return a.name == b.name && !a.is_constructor && !b.is_constructor && same_params(a.params, b.params);
}

void DeclarationBinder::bind_record(const ast::RecordDef& def, std::vector<BStmt>* out, const Membership* member) {
    std::optional<ClassNames> around;
    if (!def.scope.empty() && !def.arguments) {  // `struct Engine::Parts { ... };`: declared in the class
        const auto outer = ctx_.type_resolver->find_class(def.scope, nullptr, def.name_range);
        if (!outer) {
            return;
        }
        around.emplace(ctx_, outer);
        if (ctx_.symbols.current().find(def.name) == nullptr) {
            ctx_.report(DiagnosticFactory::no_member(def.name_range, ctx_.types.record_at(*outer).name, def.name,
                                                     std::nullopt));
            return;
        }
    }
    const auto declared = declare_record(def, member);
    if (!declared || !def.has_body) {
        return;
    }
    const std::uint32_t record = *declared;
    TypeTable& types = ctx_.types;
    Bodies own_bodies;
    Bodies& bodies = member != nullptr ? *member->bodies : own_bodies;
    bind_bases(record, def);
    {
        const ClassAccess access(ctx_, record);
        ctx_.symbols.enter_scope(types.record_at(record).statics);
        bind_fields(record, def, out, bodies);
        declare_methods(record, def, bodies);
        for (const auto& t : def.method_templates) {
            ctx_.templates->declare_member(record, t);
        }
        UsingBinder(ctx_).bind_members(record, def);
        declare_friends(record, def, bodies);
        ctx_.symbols.leave_namespace();
    }
    find_virtual_functions(record);
    layout_record(record);
    if (const auto id = declare_destructor(record, def.name, def.name_range)) {
        bodies.emplace_back(*id, nullptr);
    }
    declare_default_equality(record, def.name_range, bodies);
    types.record_at(record).complete = true;
    if (types.record_at(record).library) {
        const Symbol* const element = ctx_.symbols.lookup_inside(*types.record_at(record).statics, {}, "value_type");
        if (element != nullptr && element->kind == SymbolKind::Type) {
            types.record_at(record).element = types.plain(element->type);
        }
    }
    build_dispatch(record);
    declare_copies(record);

    // Its own bodies, and those of the classes inside it: they see all of it.
    for (const auto& [id, decl] : own_bodies) {
        // Virtual functions are in the dispatch table: defined now. Those of the library wait until something
        // uses them, and so do the ones written in a class template, but for its implicit members (decl == nullptr).
        if (deferred_bodies != nullptr && decl != nullptr && !ctx_.functions[id].is_virtual) {
            deferred_bodies->emplace_back(id, decl);
        } else if (ctx_.library_depth > 0 && !ctx_.functions[id].is_virtual) {
            define_when_used(id, decl);
        } else {
            define_body(id, decl);
        }
    }
    ctx_.bodies->class_defined(record);
}

std::optional<std::uint32_t> DeclarationBinder::declare_record(const ast::RecordDef& def, const Membership* member) {
    TypeTable& types = ctx_.types;
    Scope& scope = ctx_.symbols.current();
    std::uint32_t record = 0;
    if (const Symbol* const existing = scope.find(def.name)) {
        const bool declared = existing->kind == SymbolKind::Type && types.is_record(existing->type);
        if (!declared || (types.record(existing->type).complete && def.has_body)) {
            if (existing->kind != SymbolKind::Poisoned) {
                ctx_.report(DiagnosticFactory::redefinition(def.name_range, def.name));
            }
            return std::nullopt;
        }
        record = types.info(existing->type).decl;
    } else {
        RecordInfo info;
        info.name = member != nullptr ? types.record_at(member->record).name + "::" + def.name : def.name;
        info.own_name = def.name;
        info.is_class = def.is_class;
        info.library = ctx_.library_depth > 0;
        info.range = def.name_range;
        info.statics = ctx_.symbols.new_class_scope();
        if (member != nullptr) {
            info.outer = member->record;
            info.enclosing = member->record;
        } else if (ctx_.fn != nullptr) {
            info.enclosing = ctx_.class_around();
            info.friend_of = ctx_.functions[ctx_.fn->function].friend_of;
        }
        const TypeRef type = types.add_record(std::move(info));
        record = types.info(type).decl;
        Symbol symbol = ctx_.type_symbol(type);
        symbol.range = def.name_range;
        scope.add(def.name, symbol);
    }
    if (def.has_body) {
        types.record_at(record).is_final = def.is_final;
        types.record_at(record).nodiscard = def.attributes.nodiscard;
        types.record_at(record).home = &ctx_.symbols.enclosing_namespace();
    } else if (ctx_.library_depth == 0 && !types.record_at(record).complete) {
        ctx_.bodies->await_class(record);
    }
    return record;
}

void DeclarationBinder::bind_bases(std::uint32_t record, const ast::RecordDef& def) {
    TypeTable& types = ctx_.types;
    for (const auto& base : def.bases) {
        if (!base.expands.empty()) {
            ctx_.report(DiagnosticFactory::nothing_to_expand(base.range));
            continue;
        }
        const auto resolved = ctx_.type_resolver->resolve_spec(base.type);
        if (!resolved) {
            continue;
        }
        const TypeRef type = resolved->type;
        if (!types.is_record(type) || !types.record(type).complete) {
            ctx_.report(DiagnosticFactory::unknown_type(base.range, base.name, std::nullopt));
            continue;
        }
        if (types.record(type).is_final) {
            ctx_.report(DiagnosticFactory::declaration_not_allowed(base.range, "inheriting from a final class"));
            continue;
        }
        BaseInfo info;
        info.record = types.info(type).decl;
        info.type = type;
        info.access = base.access;
        info.is_virtual = base.is_virtual;
        info.range = base.range;
        types.record_at(record).bases.push_back(info);
        if (Scope* const inherited = types.record_at(info.record).statics) {
            types.record_at(record).statics->add_using(inherited);  // its names are visible in the class too
        }
    }
}

void DeclarationBinder::bind_fields(std::uint32_t record, const ast::RecordDef& def, std::vector<BStmt>* out,
                                    Bodies& bodies) {
    // In the order they are written: a constant gives the size of the array that follows it (`int cells[size];`).
    TypeTable& types = ctx_.types;
    std::shared_ptr<const std::vector<Scope*>> home;
    auto next_type = def.types.begin();
    for (std::size_t i = 0; i <= def.fields.size(); ++i) {
        for (; next_type != def.types.end() && next_type->fields_before <= i; ++next_type) {
            bind_member_type(record, *next_type, out, bodies);
        }
        if (i == def.fields.size()) {
            break;
        }
        const ast::FieldDecl& field = def.fields[i];
        for (const auto& var : field.vars) {
            if (field.type.is_static) {
                declare_static_member(record, field, var, out);
                continue;
            }
            auto resolved = ctx_.type_resolver->resolve(field.type, var.declarator);
            if (!resolved) {
                continue;
            }
            TypeRef ft = resolved->type;
            std::optional<TypeRef> reference;
            if (types.is_reference(ft)) {  // the object keeps where the other one is
                reference = ft;
                ft = types.pointer_to(types.info(ft).target, types.info(ft).target_const);
            }
            if (resolved->is_auto || types.is_void(ft) || (types.is_array(ft) && types.info(ft).count == 0)) {
                ctx_.report(
                    DiagnosticFactory::declaration_not_allowed(var.declarator.range, "this kind of data member"));
                continue;
            }
            if (types.is_record(ft) && !types.record(ft).complete) {
                ctx_.report(DiagnosticFactory::unknown_type(var.declarator.range, types.name(ft), std::nullopt));
                continue;
            }
            RecordInfo& info = types.record_at(record);
            const bool duplicate = std::any_of(info.fields.begin(), info.fields.end(),
                                               [&](const FieldInfo& f) { return f.name == var.declarator.name; });
            if (duplicate) {
                ctx_.report(DiagnosticFactory::redefinition(var.declarator.range, var.declarator.name));
                continue;
            }
            FieldInfo f;
            f.name = var.declarator.name;
            f.type = ft;
            f.reference = reference;
            f.deref = reference.has_value();
            f.is_const = resolved->is_const && !reference;
            f.is_mutable = field.type.is_mutable;
            f.access = field.access;
            if (var.style != ast::InitStyle::None) {
                if (!home) {
                    home = std::make_shared<const std::vector<Scope*>>(ctx_.symbols.lasting());
                }
                f.default_init = &var;
                f.default_home = home;
            }
            f.range = var.declarator.range;
            info.fields.push_back(std::move(f));
        }
    }
}

void DeclarationBinder::bind_member_type(std::uint32_t record, const ast::MemberType& type, std::vector<BStmt>* out,
                                         Bodies& bodies) {
    const ast::Stmt& declaration = *type.declaration;
    const Membership member{record, &bodies};
    Scope& names = *ctx_.types.record_at(record).statics;
    const auto belongs = [&](const std::string& name) {
        if (Symbol* const symbol = names.find(name)) {
            symbol->member_of = record;
            symbol->member_access = static_cast<std::uint8_t>(type.access);
        }
    };
    std::visit(detail::Overloaded{
                   [&](const ast::AliasDecl& a) {
                       bind_alias(a, declaration.range);
                       belongs(a.name);
                   },
                   [&](const ast::RecordDef& r) {
                       bind_record(r, out, &member);
                       belongs(r.name);
                   },
                   [&](const ast::EnumDef& e) {
                       bind_enum(e, declaration.range);
                       belongs(e.name);
                       if (!e.scoped) {
                           for (const auto& enumerator : e.enumerators) {
                               belongs(enumerator.name);
                           }
                       }
                   },
                   [&](const ast::UsingDecl& u) {
                       for (const std::string& name : UsingBinder(ctx_).bind(u, declaration.range)) {
                           belongs(name);
                       }
                   },
                   [&](const ast::TemplateDecl& t) {
                       ctx_.templates->declare(t, declaration.range, record);
                       if (const auto* const inner = std::get_if<ast::RecordDef>(&t.inner->node)) {
                           belongs(inner->name);
                       } else if (const auto* const alias = std::get_if<ast::AliasDecl>(&t.inner->node)) {
                           belongs(alias->name);
                       } else if (const auto* const vars = std::get_if<ast::DeclStmt>(&t.inner->node)) {
                           belongs(vars->vars.front().declarator.name);
                       }
                   },
                   [](const auto&) {},
               },
               declaration.node);
}

void DeclarationBinder::declare_methods(std::uint32_t record, const ast::RecordDef& def, Bodies& bodies) {
    TypeTable& types = ctx_.types;
    for (const auto& m : def.methods) {
        const std::string& name = m.declarator.name;
        const bool ctor = name == def.name;
        const bool dtor = name == "~" + def.name;
        if ((m.is_constructor && !ctor) || (m.is_destructor && !dtor)) {
            ctx_.report(
                DiagnosticFactory::declaration_not_allowed(m.declarator.range, "function without a return type"));
            continue;
        }
        if (m.is_static && (ctor || dtor || m.is_virtual || m.is_pure || m.is_override || m.is_const)) {
            ctx_.report(DiagnosticFactory::declaration_not_allowed(
                m.declarator.range, "static constructor, destructor or virtual function"));
            continue;
        }
        if (name == "operator[]" && m.params.size() != 1 &&
            !ctx_.features.allow(Feature::MultidimensionalSubscript, m.declarator.range)) {
            continue;  // C++23: an operator[] with several parameters
        }
        if (ctor && m.is_virtual) {
            ctx_.report(DiagnosticFactory::declaration_not_allowed(m.declarator.range, "virtual constructor"));
            continue;
        }
        auto sig = resolve_signature(m, ctor || dtor);
        if (!sig) {
            continue;
        }
        FunctionInfo info;
        info.name = name;
        info.display = types.record_at(record).name + "::" + name;
        info.return_type = sig->return_type;
        info.params = std::move(sig->params);
        info.range = m.declarator.range;
        info.decl = &m;
        info.record = record;
        info.is_const = m.is_const;
        info.is_virtual = m.is_virtual || m.is_pure || m.is_override || m.is_final;
        info.is_pure = m.is_pure;
        info.is_constructor = ctor;
        info.is_destructor = dtor;
        info.access = m.access;
        info.deleted = m.is_deleted;
        info.is_explicit = m.is_explicit;
        info.is_static = m.is_static;
        info.is_constexpr = m.return_type.is_constexpr;
        info.is_consteval = m.return_type.is_consteval && ctx_.features.allow(Feature::Consteval, m.return_type.range);
        if (m.is_defaulted) {
            // `= default`: the compiler's version of a copy or move constructor
            // or assignment, or of a comparison (C++20); other members get an empty body.
            info.implicit = defaulted(info, types);
            if (compares(info.implicit) && !ctx_.features.allow(Feature::ThreeWayComparison, m.declarator.range)) {
                info.implicit = FunctionInfo::Implicit::None;
            }
            if (info.implicit != FunctionInfo::Implicit::None) {
                info.params[0].name = "__other";
                // `auto operator<=>(...) const = default;` returns the members' common
                // category, known now: strong_ordering, or partial_ordering with a double.
                if (info.implicit == FunctionInfo::Implicit::ThreeWayComparison && m.return_type.name == "auto") {
                    bool floating = false;
                    for (const FieldInfo& f : types.record_at(record).fields) {
                        floating = floating || types.kind(f.type) == TypeKind::Double;
                    }
                    const Symbol* category =
                        ctx_.symbols.lookup_qualified({"std"}, floating ? "partial_ordering" : "strong_ordering");
                    if (category != nullptr && category->kind == SymbolKind::Type) {
                        info.return_type = category->type;
                    }
                }
            }
        }

        RecordInfo& rec = types.record_at(record);
        bool duplicate = false;
        auto check = [&](const std::vector<std::uint32_t>& ids) {
            for (const std::uint32_t other : ids) {
                if (same_params(ctx_.functions[other].params, info.params) &&
                    ctx_.functions[other].is_const == info.is_const) {
                    duplicate = true;
                }
            }
        };
        if (ctor) {
            check(rec.constructors);
        } else if (dtor) {
            duplicate = rec.destructor.has_value();
        } else if (auto it = rec.methods.find(name); it != rec.methods.end()) {
            check(it->second);
        }
        if (duplicate) {
            ctx_.report(DiagnosticFactory::redefinition(m.declarator.range, info.display));
            continue;
        }
        const bool copies = info.implicit != FunctionInfo::Implicit::None && !compares(info.implicit);
        info.defined = info.defined || copies;
        const std::uint32_t id = add_function(std::move(info));
        RecordInfo& r = types.record_at(record);
        if (ctor) {
            r.constructors.push_back(id);
            r.user_constructors = true;
        } else if (dtor) {
            r.destructor = id;
        } else {
            r.methods[name].push_back(id);
        }
        if (m.is_static) {  // also callable as `Class::name(...)`
            Symbol functions;
            functions.kind = SymbolKind::Functions;
            functions.range = m.declarator.range;
            Scope& names = *types.record_at(record).statics;
            Symbol* entry = names.add(name, functions);
            if (entry == nullptr) {
                entry = names.find(name);
            }
            if (entry->kind == SymbolKind::Functions) {
                entry->functions.push_back(Callee{false, id});
            }
        }
        if (m.body || (m.is_defaulted && !copies)) {  // defaulted copies: see declare_copies
            bodies.emplace_back(id, &m);
        }
    }
}

void DeclarationBinder::find_virtual_functions(std::uint32_t record) {
    const TypeTable& types = ctx_.types;
    RecordInfo& r = ctx_.types.record_at(record);
    std::vector<std::uint32_t> members;
    for (const auto& [name, ids] : r.methods) {
        std::ranges::copy_if(ids, std::back_inserter(members), [&](std::uint32_t id) {
            return ctx_.functions[id].record == record;  // not one that it takes from a base (`using Base::grow;`)
        });
    }
    if (r.destructor) {
        members.push_back(*r.destructor);
    }
    std::sort(members.begin(), members.end());
    for (const std::uint32_t id : members) {
        FunctionInfo& fn = ctx_.functions[id];
        bool base_virtual = false;
        std::vector<std::uint32_t> pending;
        pending.reserve(r.bases.size());
        for (const BaseInfo& b : r.bases) {
            pending.push_back(b.record);
        }
        while (!pending.empty()) {
            const std::uint32_t current = pending.back();
            pending.pop_back();
            for (const std::uint32_t v : types.record_at(current).virtual_functions) {
                base_virtual = base_virtual || overrides(id, v);
            }
            for (const BaseInfo& b : types.record_at(current).bases) {
                pending.push_back(b.record);
            }
        }
        if (fn.decl != nullptr && fn.decl->is_override && !base_virtual) {
            ctx_.report(DiagnosticFactory::nothing_to_override(fn.range, fn.display));
        }
        fn.is_virtual = fn.is_virtual || base_virtual;
        if (fn.is_virtual) {
            r.virtual_functions.push_back(id);
        }
    }
    r.has_header = !r.virtual_functions.empty() || std::ranges::any_of(r.bases, [&](const BaseInfo& b) {
        return b.is_virtual || types.record_at(b.record).has_header;
    });
}

void DeclarationBinder::declare_default_equality(std::uint32_t record, SourceRange range, Bodies& bodies) {
    TypeTable& types = ctx_.types;
    const RecordInfo& r = types.record_at(record);
    const auto three_way = r.methods.find("operator<=>");
    if (three_way == r.methods.end() || r.methods.contains("operator==") ||
        std::ranges::none_of(three_way->second, [&](std::uint32_t id) {
            return ctx_.functions[id].implicit == FunctionInfo::Implicit::ThreeWayComparison;
        })) {
        return;
    }
    FunctionInfo info;
    info.name = "operator==";
    info.display = r.name + "::operator==";
    info.return_type = TypeTable::kBool;
    info.range = range;
    info.record = record;
    info.is_const = true;
    info.implicit = FunctionInfo::Implicit::EqualityComparison;
    ParamInfo other;
    other.name = "__other";
    other.type = types.reference_to(types.record_type(record), true);
    info.params.push_back(other);
    const std::uint32_t id = add_function(std::move(info));
    types.record_at(record).methods["operator=="].push_back(id);
    bodies.emplace_back(id, nullptr);
}

std::optional<std::uint32_t> DeclarationBinder::declare_destructor(std::uint32_t record, const std::string& name,
                                                                   SourceRange range) {
    TypeTable& types = ctx_.types;
    const RecordInfo& r = types.record_at(record);
    bool needs = false;
    bool virtual_base = false;
    for (const BaseInfo& b : r.bases) {
        const auto base = types.record_at(b.record).destructor;
        needs = needs || ctx_.initializers->needs_destruction(b.type);
        virtual_base = virtual_base || (base && ctx_.functions[*base].is_virtual);
    }
    for (const FieldInfo& f : r.fields) {
        needs = needs || ctx_.initializers->needs_destruction(f.type);
    }
    if (r.destructor || (!needs && !virtual_base)) {
        return std::nullopt;
    }
    FunctionInfo info;
    info.name = "~" + name;
    info.display = r.name + "::~" + name;
    info.return_type = TypeTable::kVoid;
    info.range = range;
    info.record = record;
    info.is_destructor = true;
    info.is_virtual = virtual_base;
    const std::uint32_t id = add_function(std::move(info));
    types.record_at(record).destructor = id;
    if (virtual_base) {
        types.record_at(record).virtual_functions.push_back(id);
    }
    return id;
}

DeclarationBinder::Takes DeclarationBinder::takes(const FunctionInfo& fn, TypeRef type) const {
    const TypeTable& types = ctx_.types;
    if (fn.params.size() != 1) {
        return Takes::Other;
    }
    const TypeRef param = fn.params.front().type;
    if (param == type) {
        return Takes::Copy;  // operator=(T)
    }
    if (!types.is_reference(param) || types.info(param).target != type) {
        return Takes::Other;
    }
    return types.is_rvalue_reference(param) ? Takes::Move : Takes::Copy;
}

std::optional<std::uint32_t> DeclarationBinder::copier(TypeRef type, bool assign, bool move, std::uint32_t user) const {
    const TypeTable& types = ctx_.types;
    const RecordInfo& r = types.record(type);
    const auto assignments = r.methods.find("operator=");
    std::optional<std::uint32_t> chosen;
    for (const std::uint32_t id : assign ? assignments->second : r.constructors) {
        const FunctionInfo& fn = ctx_.functions[id];
        const Takes how = takes(fn, type);
        if (how == Takes::Move && move) {
            chosen = id;
            break;  // better than a copy for an object about to go
        }
        const bool takes_const =
            how == Takes::Copy && (fn.params.front().type == type || types.info(fn.params.front().type).target_const);
        if (takes_const) {
            chosen = id;
        }
    }
    if (!chosen || ctx_.functions[*chosen].deleted ||
        !ctx_.expressions->members().accessible(ctx_.functions[*chosen].access, types.info(type).decl, user)) {
        return std::nullopt;
    }
    return chosen;
}

void DeclarationBinder::declare_copies(std::uint32_t record) {
    TypeTable& types = ctx_.types;
    const TypeRef type = types.record_type(record);

    // What the class declares itself: it replaces the implicit members, or keeps them from existing.
    struct Declared {
        bool copy = false;
        bool move = false;
    };
    const auto declared = [&](const std::vector<std::uint32_t>& ids) {
        Declared found;
        for (const std::uint32_t id : ids) {
            const Takes how = takes(ctx_.functions[id], type);
            found.copy = found.copy || how == Takes::Copy;
            found.move = found.move || how == Takes::Move;
        }
        return found;
    };
    const RecordInfo& r = types.record_at(record);
    const auto assignments = r.methods.find("operator=");
    const bool assigns = assignments != r.methods.end();
    const Declared constructors = declared(r.constructors);
    const Declared assigners = assigns ? declared(assignments->second) : Declared{};
    const bool destructor = r.destructor && ctx_.functions[*r.destructor].decl != nullptr;
    const bool moves = constructors.move || assigners.move;

    // What its members and bases can do.
    struct Parts {
        bool trivial = true;   ///< plain cell copies
        bool movable = true;   ///< each one can be moved, or copied instead
        bool moves = false;    ///< some one is moved by a function of its own
        std::string uncopied;  ///< the first one that cannot be copied
    };
    const auto parts = [&](bool assign) {
        Parts out;
        const auto visit = [&](TypeRef t, const std::string& name) {
            while (types.is_array(t)) {
                t = types.info(t).target;
            }
            if (!types.is_record(t) || (assign ? types.record(t).trivial_assign : types.record(t).trivial_copy)) {
                return;
            }
            out.trivial = false;
            if (!copier(t, assign, false, record) && out.uncopied.empty()) {
                out.uncopied = name;
            }
            const auto mover = copier(t, assign, true, record);
            out.movable = out.movable && mover.has_value();
            out.moves = out.moves || (mover && takes(ctx_.functions[*mover], t) == Takes::Move);
        };
        for (const BaseInfo& b : r.bases) {
            visit(b.type, types.record_at(b.record).name);
        }
        for (const FieldInfo& f : r.fields) {
            visit(f.type, f.name);
            if (assign && (f.is_const || f.reference)) {  // it keeps the value that it was given
                out.trivial = false;
                out.movable = false;
                out.uncopied = out.uncopied.empty() ? f.name : out.uncopied;
            }
        }
        return out;
    };

    const auto declare = [&](FunctionInfo::Implicit kind, bool deleted, const std::string& uncopied) {
        const bool move =
            kind == FunctionInfo::Implicit::MoveConstructor || kind == FunctionInfo::Implicit::MoveAssignment;
        const RecordInfo& self = types.record_at(record);
        FunctionInfo info;
        info.is_constructor =
            kind == FunctionInfo::Implicit::CopyConstructor || kind == FunctionInfo::Implicit::MoveConstructor;
        info.name = info.is_constructor ? self.name : "operator=";
        info.display = self.name + "::" + info.name;
        info.return_type = info.is_constructor ? TypeTable::kVoid : types.reference_to(type, false);
        ParamInfo other;
        other.name = "__other";
        other.type = types.reference_to(type, !move, move);
        info.params.push_back(other);
        info.range = self.range;
        info.record = record;
        info.implicit = kind;
        info.defined = true;
        info.deleted = deleted;
        info.deleted_member = uncopied;
        const bool constructor = info.is_constructor;
        const std::uint32_t id = add_function(std::move(info));
        if (constructor) {
            types.record_at(record).constructors.push_back(id);
        } else {
            types.record_at(record).methods["operator="].push_back(id);
        }
        if (!deleted) {
            defer_copy(id);
        }
    };
    const auto members = [&](bool assign, bool trivial, const Declared& own, FunctionInfo::Implicit copy,
                             FunctionInfo::Implicit move) {
        const Parts of = parts(assign);
        const bool plain = trivial && of.trivial && !own.copy && !moves;
        if (assign) {
            types.record_at(record).trivial_assign = plain;
        } else {
            types.record_at(record).trivial_copy = plain;
        }
        // `= default` for one that cannot exist deletes it too ([dcl.fct.def.default]).
        std::vector<std::uint32_t> written;
        if (!assign) {
            written = types.record_at(record).constructors;
        } else if (assigns) {
            written = types.record_at(record).methods["operator="];
        }
        for (const std::uint32_t id : written) {
            FunctionInfo& fn = ctx_.functions[id];
            if ((fn.implicit == copy && !of.uncopied.empty()) || (fn.implicit == move && !of.movable)) {
                fn.deleted = true;
                fn.deleted_member = of.uncopied;
            } else if (fn.implicit == copy || fn.implicit == move) {
                defer_copy(id);
            }
        }
        if (!own.copy && !plain) {
            declare(copy, moves || !of.uncopied.empty(), moves ? std::string() : of.uncopied);
        }
        const bool says_nothing = !constructors.copy && !assigners.copy && !moves && !destructor;
        if (says_nothing && of.moves && of.movable) {
            declare(move, false, {});
        }
    };
    members(false, true, constructors, FunctionInfo::Implicit::CopyConstructor,
            FunctionInfo::Implicit::MoveConstructor);
    // Assigning keeps the dynamic type (the header stays), and any operator= hides the plain copy.
    members(true, !r.has_header && !assigns, assigners, FunctionInfo::Implicit::CopyAssignment,
            FunctionInfo::Implicit::MoveAssignment);
}

void DeclarationBinder::defer_copy(std::uint32_t function) {
    ctx_.bodies->defer(function, [this, function](const PendingBodies::Site& site) {
        const SourceRange previous = ctx_.implicit_site;
        if (site.range.begin.line != 0) {  // else used from another implicit member: the same site
            ctx_.implicit_site = site.range;
        }
        define_body(function, ctx_.functions[function].decl);
        ctx_.implicit_site = previous;
    });
}

void DeclarationBinder::layout_record(std::uint32_t record) {
    TypeTable& types = ctx_.types;
    RecordInfo& r = types.record_at(record);
    std::uint32_t offset = 0;
    std::uint32_t bytes = 0;
    std::uint32_t align = 1;

    // Every polymorphic subobject starts with its header. A first
    // non-virtual polymorphic base shares its header with us.
    const bool shares_header =
        !r.bases.empty() && !r.bases.front().is_virtual && types.record_at(r.bases.front().record).has_header;
    if (r.has_header && !shares_header) {
        offset = 1;
        bytes = 8;
        align = 8;
    }
    for (BaseInfo& b : r.bases) {
        if (b.is_virtual) {
            continue;
        }
        const RecordInfo& bi = types.record_at(b.record);
        b.offset = offset;
        offset += bi.nv_size;
        bytes = align_to(bytes, bi.byte_align) + bi.byte_size;
        align = std::max(align, bi.byte_align);
    }
    for (FieldInfo& f : r.fields) {
        f.offset = offset;
        offset += types.cells(f.type);
        const std::uint32_t fa = types.byte_align(f.type);
        bytes = align_to(bytes, fa) + types.byte_size(f.type);
        align = std::max(align, fa);
    }
    r.nv_size = offset;
    r.virtual_base_offsets.clear();
    for (const std::uint32_t v : ctx_.hierarchy.virtual_bases(record)) {
        const RecordInfo& vi = types.record_at(v);
        r.virtual_base_offsets.emplace_back(v, offset);
        offset += vi.nv_size;
        bytes = align_to(bytes, vi.byte_align) + vi.byte_size;
        align = std::max(align, vi.byte_align);
    }
    for (BaseInfo& b : r.bases) {
        if (!b.is_virtual) {
            continue;
        }
        for (const auto& [v, voff] : r.virtual_base_offsets) {
            if (v == b.record) {
                b.offset = voff;
            }
        }
    }
    r.size = std::max<std::uint32_t>(1, offset);
    r.byte_align = align;
    r.byte_size = std::max<std::uint32_t>(1, align_to(bytes, align));
    const bool compilers_own = std::ranges::any_of(r.constructors, [&](std::uint32_t id) {  // `A() = default;`
        const FunctionInfo& fn = ctx_.functions[id];
        return fn.params.empty() && fn.decl != nullptr && fn.decl->is_defaulted && !fn.deleted &&
               fn.access == ast::Access::Public;
    });
    r.plain_init = (!r.user_constructors || compilers_own) && !r.has_header &&
                   std::ranges::all_of(r.bases, [&](const BaseInfo& b) { return types.plain_init(b.type); }) &&
                   std::ranges::all_of(r.fields, [&](const FieldInfo& f) {
                       return f.default_init == nullptr && !f.reference && types.plain_init(f.type);
                   });
}

void DeclarationBinder::collect_subobjects(std::uint32_t complete, std::uint32_t record, std::uint32_t offset,
                                           std::vector<std::pair<std::uint32_t, std::uint32_t>>& out) const {
    const RecordInfo& r = ctx_.types.record_at(record);
    if (r.has_header) {
        const auto entry = std::pair{record, offset};
        if (std::find(out.begin(), out.end(), entry) == out.end()) {
            out.push_back(entry);
        }
    }
    for (const BaseInfo& b : r.bases) {
        if (!b.is_virtual) {
            collect_subobjects(complete, b.record, offset + b.offset, out);
        }
    }
}

std::optional<std::pair<std::uint32_t, std::uint32_t>> DeclarationBinder::final_overrider(
    std::uint32_t record, std::uint32_t offset, std::uint32_t target_record, std::uint32_t target_offset,
    std::uint32_t function) const {
    // Path from the complete object down to the target subobject; the most
    // derived class on that path that declares an overrider wins.
    const RecordInfo& complete = ctx_.types.record_at(record);
    std::vector<std::pair<std::uint32_t, std::uint32_t>> path;
    auto find = [&](auto&& self, std::uint32_t current, std::uint32_t off) -> bool {
        path.emplace_back(current, off);
        if (current == target_record && off == target_offset) {
            return true;
        }
        for (const BaseInfo& b : ctx_.types.record_at(current).bases) {
            std::uint32_t boff = off + b.offset;
            if (b.is_virtual) {
                for (const auto& [v, voff] : complete.virtual_base_offsets) {
                    if (v == b.record) {
                        boff = offset + voff;
                    }
                }
            }
            if (self(self, b.record, boff)) {
                return true;
            }
        }
        path.pop_back();
        return false;
    };
    if (!find(find, record, offset)) {
        return std::nullopt;
    }
    for (const auto& [rec, off] : path) {
        for (const std::uint32_t id : ctx_.types.record_at(rec).virtual_functions) {
            if (id == function || overrides(id, function)) {
                return std::pair{id, off};
            }
        }
    }
    return std::pair{function, target_offset};
}

void DeclarationBinder::build_dispatch(std::uint32_t record) {
    TypeTable& types = ctx_.types;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> subs;
    collect_subobjects(record, record, 0, subs);
    for (const auto& [v, voff] : types.record_at(record).virtual_base_offsets) {
        collect_subobjects(record, v, voff, subs);
    }
    std::vector<RecordInfo::Subobject> out;
    bool abstract = false;
    for (const auto& [sub, off] : subs) {
        RecordInfo::Subobject s;
        s.record = sub;
        s.offset = off;
        for (const std::uint32_t f : types.record_at(sub).virtual_functions) {
            auto overrider = final_overrider(record, 0, sub, off, f);
            VirtualSlot slot;
            slot.name = ctx_.functions[f].display;
            slot.function = overrider ? overrider->first : f;
            slot.this_offset = overrider ? overrider->second : off;
            slot.is_pure = ctx_.functions[slot.function].is_pure;
            abstract = abstract || slot.is_pure;
            s.slots.push_back(std::move(slot));
        }
        out.push_back(std::move(s));
    }
    RecordInfo& r = types.record_at(record);
    r.subobjects = std::move(out);
    r.is_abstract = abstract;
}

// =============================================================================
// Enums and aliases
// =============================================================================

std::optional<TypeRef> DeclarationBinder::declare_enum(const ast::EnumDef& def) {
    TypeTable& types = ctx_.types;
    Scope& scope = ctx_.symbols.current();
    TypeRef underlying = TypeTable::kInt;
    if (def.base) {  // `enum Color : unsigned char`
        const auto base = ctx_.type_resolver->resolve_spec(*def.base);
        if (!base) {
            return std::nullopt;
        }
        if (!types.is_integral(base->type) || types.is_enum(base->type)) {
            ctx_.report(DiagnosticFactory::cannot_convert(def.base->range, types.name(base->type), "int"));
            return std::nullopt;
        }
        underlying = base->type;
    }
    if (const Symbol* const known = scope.find(def.name)) {
        // `enum class Color;` can be repeated, and defined once.
        const bool same = known->kind == SymbolKind::Type && types.is_enum(known->type) &&
                          types.enum_info(known->type).scoped == def.scoped &&
                          (!def.has_body || !types.enum_info(known->type).complete);
        if (!same) {
            ctx_.report(DiagnosticFactory::redefinition(def.name_range, def.name));
            return std::nullopt;
        }
        return known->type;
    }
    if (!def.has_body && !def.scoped && !def.base) {
        ctx_.report(DiagnosticFactory::unknown_type(def.name_range, def.name, std::nullopt));
        return std::nullopt;
    }
    EnumInfo info;
    info.name = def.name;
    info.scoped = def.scoped;
    info.fixed = def.scoped || def.base.has_value();
    info.underlying = underlying;
    info.home = &ctx_.symbols.enclosing_namespace();
    const TypeRef type = types.add_enum(std::move(info));
    Symbol t;
    t.kind = SymbolKind::Type;
    t.type = type;
    t.range = def.name_range;
    scope.add(def.name, t);
    return type;
}

void DeclarationBinder::bind_enum(const ast::EnumDef& def, SourceRange /*range*/) {
    TypeTable& types = ctx_.types;
    Scope& scope = ctx_.symbols.current();
    const auto declared = declare_enum(def);
    if (!declared || !def.has_body) {
        return;
    }
    const TypeRef type = *declared;
    types.enum_info(type).complete = true;

    std::int64_t next = 0;
    for (const auto& e : def.enumerators) {
        std::int64_t value = next;
        if (e.value) {
            auto bound = ctx_.expressions->bind_rvalue(*e.value);
            if (!bound) {
                continue;
            }
            auto constant = ctx_.constants.integer(*bound);
            if (!constant || !(types.is_integral(bound->type) || types.is_enum(bound->type))) {
                ctx_.report(DiagnosticFactory::not_constant(e.value->range));
                continue;
            }
            value = *constant;
        }
        EnumInfo& info = types.enum_info(type);
        if (!info.fixed && !TypeTable::holds(types.kind(info.underlying), value)) {
            // Without a type of its own, it has one where its values fit.
            info.underlying = TypeTable::holds(TypeKind::UInt, value) ? TypeTable::kUInt : TypeTable::kLong;
        } else if (!TypeTable::holds(types.kind(info.underlying), value)) {
            ctx_.report(DiagnosticFactory::integer_out_of_range(e.range, std::to_string(value)));
            continue;
        }
        next = value + 1;
        info.enumerators.emplace_back(e.name, value);
        if (!def.scoped) {
            Symbol c;
            c.kind = SymbolKind::Constant;
            c.type = type;
            c.value = value;
            c.range = e.range;
            if (scope.add(e.name, c) == nullptr) {
                ctx_.report(DiagnosticFactory::redefinition(e.range, e.name));
            }
        }
    }
}

void DeclarationBinder::bind_alias(const ast::AliasDecl& alias, SourceRange range) {
    auto resolved = ctx_.type_resolver->resolve(alias.type);
    Scope& scope = ctx_.symbols.current();
    if (!resolved || resolved->is_auto) {
        Symbol p;
        p.kind = SymbolKind::Poisoned;
        scope.add(alias.name, p);
        return;
    }
    Symbol t = ctx_.type_symbol(resolved->type);
    t.range = range;
    t.is_const = resolved->is_const;  // `using Fixed = const int;`
    if (scope.add(alias.name, t) == nullptr) {
        ctx_.report(DiagnosticFactory::redefinition(range, alias.name));
    }
}

void DeclarationBinder::poison(const ast::Stmt& stmt) {
    Scope& scope = ctx_.symbols.current();
    auto add = [&](const std::string& name) {
        if (!name.empty() && scope.find(name) == nullptr) {
            Symbol p;
            p.kind = SymbolKind::Poisoned;
            scope.add(name, p);
        }
    };
    std::visit(detail::Overloaded{
                   [&](const ast::DeclStmt& d) {
                       for (const auto& v : d.vars) {
                           add(v.declarator.name);
                       }
                   },
                   [&](const ast::FunctionDef& f) {
                       if (f.decl.scope.empty()) {
                           add(f.decl.declarator.name);
                       }
                   },
                   [&](const ast::RecordDef& r) { add(r.name); },
                   [&](const ast::EnumDef& e) {
                       add(e.name);
                       if (!e.scoped) {
                           for (const auto& en : e.enumerators) {
                               add(en.name);
                           }
                       }
                   },
                   [&](const ast::AliasDecl& a) { add(a.name); },
                   [&](const auto&) {},
               },
               stmt.node);
}

const ast::DeclStmt* DeclarationBinder::as_object_declaration(const ast::FunctionDecl& decl) {
    if (!decl.object_reading || decl.body) {
        return nullptr;
    }
    // C++ reads it as a function whenever it can be one: it is an object only
    // if some "parameter" cannot be a type (a literal, a variable, a call...).
    const auto& args = decl.object_reading->vars.front().args;
    const bool function = std::all_of(args.begin(), args.end(), [&](const ast::Expr& a) { return names_type(a); });
    return function ? nullptr : decl.object_reading.get();
}

bool DeclarationBinder::names_type(const ast::Expr& e) const {
    const auto lookup = [&](const std::vector<std::string>& scope, const std::string& name) {
        return scope.empty() ? ctx_.symbols.lookup(name) : ctx_.symbols.lookup_qualified(scope, name);
    };
    // `T(a)` with a type T: a parameter `a` in parentheses, or a function that takes some `a`.
    const auto takes_types = [&](const std::vector<ast::Expr>& args) {
        return (args.size() == 1 && names_parameter(args.front())) ||
               std::all_of(args.begin(), args.end(), [&](const ast::Expr& a) { return names_type(a); });
    };
    return std::visit(
        detail::Overloaded{
            [](const ast::BoolLiteral&) { return false; },
            [](const ast::NullptrLiteral&) { return false; },
            [&](const ast::Identifier& id) {
                if (id.scope.empty() && ctx_.expressions->names_member(id.name)) {
                    return false;
                }
                const Symbol* s = lookup(id.scope, id.name);
                return s == nullptr || (s->kind != SymbolKind::Variable && s->kind != SymbolKind::Constant &&
                                        s->kind != SymbolKind::Functions);
            },
            [&](const ast::CallExpr& call) {
                if (call.callee_expr) {
                    return names_type(*call.callee_expr);
                }
                const Symbol* s = lookup(call.scope, call.callee);
                const bool type =
                    s != nullptr && (s->kind == SymbolKind::Type ||
                                     (s->kind == SymbolKind::Template && !ctx_.templates->function_templates_only(*s)));
                return type && takes_types(call.args);
            },
            [&](const ast::CastExpr& cast) { return names_parameter(*cast.operand) || names_type(*cast.operand); },
            [&](const ast::SubscriptExpr& sub) { return names_type(*sub.base); },  // `T[3]`
            [&](const ast::BinaryExpr& bin) { return names_type(*bin.lhs); },      // `T* p`, `T& r`
            [](const auto&) { return false; },
        },
        e.node);
}

bool DeclarationBinder::names_parameter(const ast::Expr& e) const {
    return std::visit(detail::Overloaded{
                          [](const ast::Identifier& id) { return id.scope.empty(); },
                          [&](const ast::SubscriptExpr& sub) { return names_parameter(*sub.base); },
                          [&](const ast::CallExpr& call) {
                              return !call.callee_expr && call.scope.empty() && call.template_args.empty() &&
                                     std::all_of(call.args.begin(), call.args.end(),
                                                 [&](const ast::Expr& a) { return names_type(a); });
                          },
                          [](const auto&) { return false; },
                      },
                      e.node);
}

std::uint32_t DeclarationBinder::implicit_default_constructor(std::uint32_t record, SourceRange site) {
    TypeTable& types = ctx_.types;
    if (const auto existing = types.record_at(record).implicit_default_constructor) {
        return *existing;
    }
    const RecordInfo& r = types.record_at(record);
    FunctionInfo info;
    info.name = r.name;
    info.display = r.name + "::" + r.name;
    info.return_type = TypeTable::kVoid;
    info.range = r.range;
    info.record = record;
    info.is_constructor = true;
    info.implicit = FunctionInfo::Implicit::DefaultConstructor;
    info.defined = true;
    const std::uint32_t id = add_function(std::move(info));
    types.record_at(record).implicit_default_constructor = id;
    const SourceRange previous = ctx_.implicit_site;
    ctx_.implicit_site = site;
    define_body(id, nullptr);
    ctx_.implicit_site = previous;
    return id;
}

void DeclarationBinder::add_implicit_constructor(std::uint32_t record, FunctionInfo info, SourceRange range) {
    const RecordInfo& r = ctx_.types.record_at(record);
    info.implicit =
        info.inherited ? FunctionInfo::Implicit::InheritedConstructor : FunctionInfo::Implicit::DefaultConstructor;
    info.name = r.name;
    info.display = r.name + "::" + r.name;
    info.return_type = TypeTable::kVoid;
    info.range = range;
    info.record = record;
    info.is_constructor = true;
    info.defined = true;
    const bool deleted = info.deleted;
    const std::uint32_t id = add_function(std::move(info));
    ctx_.types.record_at(record).constructors.push_back(id);
    if (!deleted) {
        defer_copy(id);
    }
}

std::uint32_t DeclarationBinder::thrown_index(TypeRef type) {
    auto& thrown = ctx_.program.thrown;
    for (std::size_t i = 0; i < thrown.size(); ++i) {
        if (thrown[i].type == type) {
            return static_cast<std::uint32_t>(i);
        }
    }
    ThrownType t;
    t.type = type;
    t.name = ctx_.types.name(type);
    if (const Symbol* s = ctx_.symbols.lookup_qualified({"std"}, t.name);
        s != nullptr && s->kind == SymbolKind::Type && s->type == type) {
        t.name = "std::" + t.name;
    }
    if (ctx_.types.is_record(type)) {
        t.destructor = ctx_.types.record(type).destructor;
    }
    thrown.push_back(std::move(t));
    return static_cast<std::uint32_t>(thrown.size() - 1);
}

std::optional<std::uint32_t> DeclarationBinder::base_offset(std::uint32_t derived, std::uint32_t base) const {
    if (derived == base) {
        return 0;
    }
    auto path = ctx_.hierarchy.find_base(derived, base);
    if (!path || path->ambiguous) {
        return std::nullopt;
    }
    if (!path->via_virtual) {
        return path->offset;
    }
    for (const auto& [record, offset] : ctx_.types.record_at(derived).virtual_base_offsets) {
        if (record == path->virtual_base) {
            return offset + path->offset_in_virtual;
        }
    }
    return std::nullopt;
}

std::optional<std::uint32_t> DeclarationBinder::catch_offset(TypeRef thrown, TypeRef caught) const {
    const TypeTable& types = ctx_.types;
    if (thrown == caught) {
        return 0;
    }
    if (types.is_pointer(thrown) && types.is_pointer(caught)) {
        const TypeInfo& t = types.info(thrown);
        const TypeInfo& c = types.info(caught);
        if (t.target == c.target && (c.target_const || !t.target_const)) {
            return 0;  // `catch (const char* s)` takes a thrown `char*`
        }
        return std::nullopt;
    }
    if (types.is_record(thrown) && types.is_record(caught)) {
        return base_offset(types.info(thrown).decl, types.info(caught).decl);  // a base catches derived exceptions
    }
    return std::nullopt;
}

void DeclarationBinder::resolve_catches() {
    TypeTable& types = ctx_.types;
    // std::exception keeps its message in `std::string __text`, whose first cell is the char*.
    std::optional<std::uint32_t> exception_record;
    std::optional<std::uint32_t> text_offset;
    if (const Symbol* s = ctx_.symbols.lookup_qualified({"std"}, "exception");
        s != nullptr && s->kind == SymbolKind::Type && types.is_record(s->type)) {
        exception_record = types.info(s->type).decl;
        for (const FieldInfo& f : types.record_at(*exception_record).fields) {
            if (f.name == "__text") {
                text_offset = f.offset;
            }
        }
    }
    for (ThrownType& t : ctx_.program.thrown) {
        if (exception_record && text_offset && types.is_record(t.type)) {
            if (auto base = base_offset(types.info(t.type).decl, *exception_record)) {
                t.message_offset = *base + *text_offset;
            }
        }
    }
    for (auto& table : ctx_.program.catch_tables) {
        for (CatchClauseInfo& clause : table) {
            if (clause.catch_all) {
                continue;
            }
            for (std::size_t i = 0; i < ctx_.program.thrown.size(); ++i) {
                if (auto offset = catch_offset(ctx_.program.thrown[i].type, clause.type)) {
                    clause.matches.emplace_back(static_cast<std::uint32_t>(i), *offset);
                }
            }
        }
    }
}

void DeclarationBinder::finish(std::vector<BStmt>& script) {
    resolve_catches();
    script.insert(script.begin(), std::make_move_iterator(before_script_.begin()),
                  std::make_move_iterator(before_script_.end()));
    for (const auto& [symbol, member] : statics_) {
        if (member.needs_construction && !member.defined) {
            ctx_.report(DiagnosticFactory::undefined_function(member.range, member.display));
        }
    }
    for (const std::uint32_t id : ctx_.called) {
        const FunctionInfo& fn = ctx_.functions[id];
        if (!fn.defined && !fn.is_pure && !fn.deleted) {
            ctx_.report(DiagnosticFactory::undefined_function(fn.range, fn.display));
        }
    }
    if (main_ && ctx_.functions[*main_].defined) {
        auto call = ctx_.expressions->make_call(Callee{false, *main_}, {}, ctx_.functions[*main_].range);
        if (call) {
            script.push_back(wrap(call->range, BExprStmt{std::move(*call)}));
        }
    }
}

}  // namespace cppi::sema
