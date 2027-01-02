/// @file StatementBinder.cpp
/// @brief Implementation of StatementBinder.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/StatementBinder.hpp"

#include "sema/DeclarationBinder.hpp"
#include "sema/ExpressionBinder.hpp"
#include "sema/InitializerBinder.hpp"
#include "sema/Intrinsics.hpp"
#include "sema/LvalueCloner.hpp"
#include "sema/Nesting.hpp"
#include "sema/TemplateEngine.hpp"
#include "sema/TypeResolver.hpp"
#include "sema/UsingBinder.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/Overloaded.hpp"
#include "support/Trial.hpp"

#include <algorithm>
#include <iterator>
#include <set>
#include <utility>
#include <variant>

namespace cppi::sema {

using detail::DiagnosticFactory;

namespace {

/// Expressions whose evaluation changes something.
bool has_effect(const BExpr& e) {
    return std::visit(
        detail::Overloaded{
            [](const BCall&) { return true; },
            [](const BHostCall&) { return true; },
            [](const BIntrinsic&) { return true; },
            [](const BAssign&) { return true; },
            [](const BIncDec&) { return true; },
            [](const BNew&) { return true; },
            [](const BDelete&) { return true; },
            [](const BTemp& t) { return !t.init_stmts.empty(); },
            [](const BComma& c) { return has_effect(*c.lhs) || has_effect(*c.rhs); },
            [](const BConditional& c) { return has_effect(*c.then_expr) || has_effect(*c.else_expr); },
            [](const BDeref& d) { return std::holds_alternative<BCall>(d.pointer->node) && has_effect(*d.pointer); },
            [](const BLogical& l) { return has_effect(*l.rhs); },
            [](const BConvert& c) { return has_effect(*c.operand); },
            [](const BLoad& l) { return has_effect(*l.lvalue); },
            [](const auto&) { return false; },
        },
        e.node);
}

/// The call whose result `e` is, or nullptr.
const BCall* result_of(const BExpr& e) {
    const auto* const reference = std::get_if<BDeref>(&e.node);
    return std::get_if<BCall>(reference != nullptr ? &reference->pointer->node : &e.node);
}

/// A `break` that can run and leaves the statement `s` is part of: not one
/// after a return (`case 1: return 1; break;`), nor one of a nested loop or switch.
bool breaks_out(const BStmt& s);

bool breaks_out(const std::vector<BStmt>& list) {
    for (const BStmt& x : list) {
        if (breaks_out(x)) {
            return true;
        }
        if (StatementBinder::always_returns(x)) {
            return false;  // what follows never runs
        }
    }
    return false;
}

bool breaks_out(const BStmt& s) {
    return std::visit(detail::Overloaded{
                          [](const BBreak&) { return true; }, [](const BBlock& b) { return breaks_out(b.statements); },
                          [](const BIf& i) {
                              return (i.then_stmt && breaks_out(*i.then_stmt)) ||
                                     (i.else_stmt && breaks_out(*i.else_stmt));
                          },
                          [](const BTry& t) {
                              return breaks_out(*t.body) ||
                                     std::ranges::any_of(t.handlers, [](const BStmt& h) { return breaks_out(h); });
                          },
                          [](const auto&) { return false; },  // nested loops and switches own their breaks
                      },
                      s.node);
}

}  // namespace

bool StatementBinder::always_returns(const BStmt& stmt) {
    return std::visit(
        detail::Overloaded{
            [](const BReturn&) { return true; },
            [](const BThrow&) { return true; },
            [](const BTry& t) {
                return always_returns(*t.body) &&
                       std::ranges::all_of(t.handlers, [](const BStmt& h) { return always_returns(h); });
            },
            [](const BBlock& b) {
                return std::ranges::any_of(b.statements, [](const BStmt& s) { return always_returns(s); });
            },
            [](const BIf& i) {
                return i.then_stmt && i.else_stmt && always_returns(*i.then_stmt) && always_returns(*i.else_stmt);
            },
            [](const BLoop& l) {
                bool infinite = !l.condition.has_value();
                if (l.condition) {
                    const auto* c = std::get_if<BConst>(&l.condition->node);
                    infinite = c != nullptr && c->bits != 0;
                }
                return infinite && (!l.body || !breaks_out(*l.body));
            },
            [](const BSwitch& s) {
                // Without `default` some value skips every case. Otherwise it
                // returns if no case can break out of it and the last section,
                // where every case ends up by falling through, returns.
                if (!s.default_section || s.sections.empty() ||
                    std::ranges::any_of(s.sections, [](const auto& section) { return breaks_out(section); })) {
                    return false;
                }
                return std::ranges::any_of(s.sections.back(), [](const BStmt& x) { return always_returns(x); });
            },
            [](const auto&) { return false; },
        },
        stmt.node);
}

std::vector<BStmt> StatementBinder::release_temporaries(std::size_t mark) const {
    std::vector<BStmt> out;
    auto& temps = ctx_.fn->temporaries;
    for (std::size_t i = temps.size(); i-- > mark;) {
        BVar slot;
        slot.offset = temps[i].offset;
        slot.cells = ctx_.types.cells(temps[i].type);
        std::vector<BStmt> destroyed;
        ctx_.initializers->destroy(ExpressionBinder::make(temps[i].type, true, SourceRange{}, slot), temps[i].type,
                                   destroyed);
        if (destroyed.empty()) {
            continue;
        }
        ctx_.fn->released.push_back(temps[i].offset);
        BRelease release{temps[i].offset, std::exchange(destroyed, {})};
        destroyed.push_back(wrap(SourceRange{}, std::move(release)));
        for (const std::uint32_t flag : temps[i].flags) {
            BVar entered;
            entered.offset = flag;
            auto condition =
                ExpressionBinder::make(TypeTable::kBool, false, SourceRange{},
                                       BLoad{ExpressionBinder::make(TypeTable::kBool, true, SourceRange{}, entered)});
            BBlock inside;
            inside.statements = std::exchange(destroyed, {});
            destroyed.push_back(wrap(SourceRange{}, BIf{std::move(*condition),
                                                        std::make_unique<BStmt>(wrap(SourceRange{}, std::move(inside))),
                                                        nullptr,
                                                        {}}));
        }
        std::ranges::move(destroyed, std::back_inserter(out));
    }
    temps.resize(std::min(mark, temps.size()));
    return out;
}

void StatementBinder::drop_temporaries(std::size_t mark) const {
    auto& temps = ctx_.fn->temporaries;
    temps.resize(std::min(mark, temps.size()));
}

void StatementBinder::bind_statements(const std::vector<ast::Stmt>& statements, std::vector<BStmt>& out) {
    std::vector<BStmt>* current = &out;
    for (const auto& s : statements) {
        bind(s, current);
    }
}

BBlock StatementBinder::bind_block(const ast::Block& block, SourceRange range) {
    BBlock out;
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    bind_statements(block.statements, out.statements);
    ctx_.symbols.pop();
    return out;
}

BStmtPtr StatementBinder::bind_substatement(const ast::Stmt* stmt, SourceRange range) {
    auto out = std::make_unique<BStmt>();
    out->range = range;
    BBlock block;
    if (stmt != nullptr) {
        ctx_.symbols.push(Scope::Kind::Block, range.end);
        std::vector<BStmt>* current = &block.statements;
        bind(*stmt, current);
        ctx_.symbols.pop();
    }
    out->node.emplace<BBlock>(std::move(block));
    return out;
}

void StatementBinder::bind(const ast::Stmt& stmt, std::vector<BStmt>*& out) {
    const bool loop =
        std::holds_alternative<ast::ForStmt>(stmt.node) || std::holds_alternative<ast::RangeForStmt>(stmt.node) ||
        std::holds_alternative<ast::WhileStmt>(stmt.node) || std::holds_alternative<ast::DoWhileStmt>(stmt.node) ||
        std::holds_alternative<ast::SwitchStmt>(stmt.node) || std::holds_alternative<ast::TryStmt>(stmt.node);
    const Nesting nesting(ctx_, loop ? 3 : 1);
    if (ctx_.gave_up()) {
        return;
    }
    if (!ctx_.features.admit(stmt.uses)) {
        ctx_.declarations->poison(stmt);
        return;
    }
    const SourceRange range = stmt.range;
    // Simple statements are charged once each by the statement cost unit;
    // compound ones are charged through their conditions (see CodeGenerator).
    const bool simple =
        std::holds_alternative<ast::ExprStmt>(stmt.node) || std::holds_alternative<ast::DeclStmt>(stmt.node) ||
        std::holds_alternative<ast::ReturnStmt>(stmt.node) || std::holds_alternative<ast::BreakStmt>(stmt.node) ||
        std::holds_alternative<ast::ContinueStmt>(stmt.node) || std::holds_alternative<ast::ThrowStmt>(stmt.node) ||
        std::holds_alternative<ast::FunctionDef>(stmt.node);  // `T x(n);` in a block
    std::vector<BStmt>* const first_out = out;
    const std::size_t first = out->size();
    std::visit(detail::Overloaded{
                   [&](const ast::ExprStmt& s) { bind_expression(s, range, *out); },
                   [&](const ast::DeclStmt& s) { ctx_.declarations->bind_variables(s, range, out); },
                   [&](const ast::Block& b) { bind_nested_block(b, range, *out); },
                   [&](const ast::IfStmt& s) { bind_if(s, range, *out); },
                   [&](const ast::WhileStmt& s) { bind_while(s, range, *out); },
                   [&](const ast::DoWhileStmt& s) { bind_do(s, range, *out); },
                   [&](const ast::ForStmt& s) { bind_for(s, range, *out); },
                   [&](const ast::RangeForStmt& s) { bind_range_for(s, range, *out); },
                   [&](const ast::ReturnStmt& s) { bind_return(s, range, *out); },
                   [&](const ast::ThrowStmt& s) { bind_throw(s, range, *out); },
                   [&](const ast::TryStmt& s) { bind_try(s, range, *out); },
                   [&](const ast::SwitchStmt& s) { bind_switch(s, range, *out); },
                   [&](const auto&) { bind_other(stmt, out); },
               },
               stmt.node);
    if (simple && first_out->size() > first) {
        (*first_out)[first].counted = true;
    }
}

void StatementBinder::bind_other(const ast::Stmt& stmt, std::vector<BStmt>*& out) {
    const SourceRange range = stmt.range;
    std::visit(detail::Overloaded{
                   [&](const ast::BreakStmt&) { bind_jump(true, range, *out); },
                   [&](const ast::ContinueStmt&) { bind_jump(false, range, *out); },
                   [&](const ast::StaticAssert& s) { bind_static_assert(s, range); },
                   [&](const ast::FunctionDef& f) {
                       if (const ast::DeclStmt* object = ctx_.declarations->as_object_declaration(f.decl)) {
                           ctx_.declarations->bind_variables(*object, range, out);
                           return;
                       }
                       if (f.decl.is_guide) {
                           ctx_.templates->declare_guide(stmt, {}, range);
                       } else if (at_top_level(range, "function definition")) {
                           ctx_.declarations->bind_function(f.decl, range);
                       }
                   },
                   [&](const ast::RecordDef& r) { ctx_.declarations->bind_record(r, out); },
                   [&](const ast::EnumDef& e) { ctx_.declarations->bind_enum(e, range); },
                   [&](const ast::AliasDecl& a) { ctx_.declarations->bind_alias(a, range); },
                   [&](const ast::TemplateDecl& t) {
                       if (at_top_level(range, "template")) {
                           ctx_.templates->declare(t, range);
                       }
                   },
                   [&](const ast::NamespaceDef& ns) {
                       if (!at_top_level(range, "namespace")) {
                           return;
                       }
                       Scope& around = ctx_.symbols.current();
                       ctx_.symbols.enter_namespace(ns.name, ns.name_range);
                       if (ns.is_inline) {
                           around.add_using(&ctx_.symbols.current());
                       }
                       for (const auto& inner : ns.body) {
                           bind(inner, out);
                       }
                       ctx_.symbols.leave_namespace();
                   },
                   [&](const ast::UsingDecl& u) { UsingBinder(ctx_).bind(u, range); },
                   [&](const ast::NamespaceAlias& alias) { UsingBinder(ctx_).bind(alias, range); },
                   [&](const ast::ConceptDef& c) { reject(c.name_range, "concept without template"); },
                   [&](const ast::Unsupported& u) { ctx_.features.explain(u, range); },
                   [](const auto&) {},  // the rest: see bind()
               },
               stmt.node);
}

bool StatementBinder::at_top_level(SourceRange range, const char* what) const {
    if (ctx_.symbols.at_global_scope()) {
        return true;
    }
    reject(range, what);
    return false;
}

void StatementBinder::reject(SourceRange range, const char* what) const {
    ctx_.report(DiagnosticFactory::declaration_not_allowed(range, what));
}

void StatementBinder::bind_nested_block(const ast::Block& block, SourceRange range, std::vector<BStmt>& out) {
    BBlock inner = bind_block(block, range);
    BStmt& added = out.emplace_back();
    added.range = range;
    added.node.emplace<BBlock>(std::move(inner));
}

void StatementBinder::bind_jump(bool is_break, SourceRange range, std::vector<BStmt>& out) const {
    if ((is_break ? ctx_.fn->breakable_depth : ctx_.fn->loop_depth) == 0) {
        ctx_.report(DiagnosticFactory::misplaced_jump(range, is_break ? "break" : "continue"));
        return;
    }
    out.push_back(is_break ? wrap(range, BBreak{}) : wrap(range, BContinue{}));
}

bool StatementBinder::bind_in_place(const ast::CallExpr& call, SourceRange range, std::vector<BStmt>& out) {
    const bool construct = call.callee == "__cppi_construct" || call.callee == "__cppi_construct_moved";
    // __cppi_construct(p, a, b...) is T(a, b...); the others take exactly their arguments.
    const bool arity =
        call.callee == "__cppi_construct" ? !call.args.empty() : call.args.size() == (construct ? 2U : 1U);
    if (ctx_.library_depth == 0 || !call.scope.empty() || !call.template_args.empty() ||
        (!construct && call.callee != "__cppi_destroy") || !arity) {
        return false;
    }
    const TypeTable& types = ctx_.types;
    auto pointer = ctx_.expressions->bind(call.args.front());
    if (!pointer) {
        return true;
    }
    pointer = ctx_.expressions->to_rvalue(std::move(pointer));
    if (!types.is_pointer(pointer->type)) {
        ctx_.report(DiagnosticFactory::invalid_operands(range, call.callee, types.name(pointer->type), std::nullopt));
        return true;
    }
    const TypeRef type = types.info(pointer->type).target;
    // The pointer (`data_ + i`) is kept in a frame cell, so the target `*cell`
    // can be cloned: constructing and destroying refer to it more than once.
    const TypeRef pointer_type = pointer->type;
    const std::uint32_t cell = ctx_.allocate_local(1);
    const auto slot = [&] { return ExpressionBinder::make(pointer_type, true, range, BTemp{cell, 1, nullptr, {}}); };
    out.push_back(wrap(range, BStore{slot(), std::move(pointer)}));
    BDeref deref;
    deref.cells = types.cells(type);
    deref.pointer = ctx_.expressions->to_rvalue(slot());
    auto target = ExpressionBinder::make(type, true, range, std::move(deref));
    if (!construct) {
        ctx_.initializers->destroy(LvalueCloner::clone(*target), type, out);
        out.push_back(wrap(range, BUninit{std::move(target), std::max<std::uint32_t>(1, types.cells(type))}));
        return true;
    }
    const std::size_t mark = ctx_.fn->temporaries.size();
    std::vector<BExprPtr> args;  // none: value-initialized, T()
    for (auto it = call.args.begin() + 1; it != call.args.end(); ++it) {
        auto value = ctx_.expressions->bind(*it);
        if (!value) {
            drop_temporaries(mark);
            return true;
        }
        if (call.callee == "__cppi_construct_moved" && value->lvalue) {
            value->expiring = true;  // like std::move(value): T(T&&) if T has one
        }
        args.push_back(std::move(value));
    }
    ctx_.initializers->construct(std::move(target), type, std::move(args), range, out);
    for (auto& cleanup : release_temporaries(mark)) {
        out.push_back(std::move(cleanup));
    }
    return true;
}

void StatementBinder::bind_expression(const ast::ExprStmt& s, SourceRange range, std::vector<BStmt>& out) {
    if (const auto* call = std::get_if<ast::CallExpr>(&s.expr.node);
        call != nullptr && bind_in_place(*call, range, out)) {
        return;
    }
    const std::size_t mark = ctx_.fn->temporaries.size();
    auto e = ctx_.expressions->bind(s.expr, ExpressionBinder::Use::Statement);
    if (!e) {
        drop_temporaries(mark);
        return;
    }
    if (!has_effect(*e) && !ctx_.types.is_void(e->type)) {
        ctx_.report(DiagnosticFactory::expression_has_no_effect(range));
        drop_temporaries(mark);
        return;
    }
    const bool converted =
        std::holds_alternative<ast::CastExpr>(s.expr.node);  // `(void)f();` says that it is on purpose
    if (const BCall* const call = converted ? nullptr : result_of(*e);
        call != nullptr && !call->indirect && ctx_.library_depth == 0) {
        const FunctionInfo& fn = ctx_.functions[call->function];
        if (fn.attributes.nodiscard ||
            (ctx_.types.is_record(fn.return_type) && ctx_.types.record(fn.return_type).nodiscard)) {
            ctx_.report(DiagnosticFactory::unused_result(e->range, fn.display));
        }
    }
    add_expression(std::move(e), range, out);
    for (auto& cleanup : release_temporaries(mark)) {
        out.push_back(std::move(cleanup));
    }
}

std::optional<BExpr> StatementBinder::bind_condition(const ast::Condition& c, std::vector<BStmt>*& pre) {
    if (c.decl) {
        // `if (int n = count())`: declare, then test the variable.
        ctx_.declarations->bind_variables(*c.decl, c.range, pre);
        Symbol* symbol = ctx_.symbols.current().find(c.decl->vars.front().declarator.name);
        if (symbol == nullptr || symbol->kind != SymbolKind::Variable) {
            return std::nullopt;
        }
        auto var = ctx_.expressions->variable(*symbol, c.decl->vars.front().declarator.name, c.range);
        auto cond = ctx_.expressions->to_condition(ctx_.expressions->to_rvalue(std::move(var)));
        if (!cond) {
            return std::nullopt;
        }
        return std::move(*cond);
    }
    if (!c.expr) {
        return std::nullopt;
    }
    auto cond = ctx_.expressions->bind_condition(*c.expr);
    if (!cond) {
        return std::nullopt;
    }
    return std::move(*cond);
}

void StatementBinder::bind_if(const ast::IfStmt& s, SourceRange range, std::vector<BStmt>& out) {
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    BBlock outer;
    std::vector<BStmt>* inside = &outer.statements;
    const std::size_t mark = ctx_.fn->temporaries.size();
    auto cond = bind_condition(s.condition, inside);
    auto cond_cleanup = release_temporaries(mark);
    std::optional<std::int64_t> constant;
    if (s.is_constexpr && cond) {
        constant = ctx_.constants.integer(*cond);
        if (!constant) {
            ctx_.report(DiagnosticFactory::not_constant(s.condition.range));
        }
    }
    // `if constexpr`: the discarded branch is not bound at all (in a template
    // it may not even be valid for these template arguments).
    const bool keep_then = !constant || *constant != 0;
    const bool keep_else = !constant || *constant == 0;
    auto then_stmt = keep_then ? bind_substatement(s.then_stmt.get(), s.then_stmt ? s.then_stmt->range : range)
                               : bind_substatement(nullptr, range);
    BStmtPtr else_stmt;
    if (s.else_stmt && keep_else) {
        else_stmt = bind_substatement(s.else_stmt.get(), s.else_stmt->range);
    }
    ctx_.symbols.pop();
    if (!cond) {
        return;
    }
    if (constant && outer.statements.empty() && cond_cleanup.empty()) {
        // `if constexpr`: only the chosen branch remains.
        if (*constant != 0) {
            out.push_back(std::move(*then_stmt));
        } else if (else_stmt) {
            out.push_back(std::move(*else_stmt));
        }
        return;
    }
    const bool declares = !outer.statements.empty();
    (declares ? *inside : out)
        .push_back(
            wrap(range, BIf{std::move(*cond), std::move(then_stmt), std::move(else_stmt), std::move(cond_cleanup)}));
    if (declares) {
        out.push_back(wrap(range, std::move(outer)));
    }
}

void StatementBinder::bind_while(const ast::WhileStmt& s, SourceRange range, std::vector<BStmt>& out) {
    if (s.condition.decl) {
        // The declaration is re-created on every iteration: lower to
        // `for (;;) { T x = init; if (!x) break; body }`.
        ctx_.symbols.push(Scope::Kind::Block, range.end);
        BBlock body;
        std::vector<BStmt>* inside = &body.statements;
        auto cond = bind_condition(s.condition, inside);
        ++ctx_.fn->loop_depth;
        ++ctx_.fn->breakable_depth;
        auto inner = bind_substatement(s.body.get(), s.body ? s.body->range : range);
        --ctx_.fn->loop_depth;
        --ctx_.fn->breakable_depth;
        ctx_.symbols.pop();
        if (!cond) {
            return;
        }
        BIf exit;
        auto negated =
            ExpressionBinder::make(TypeTable::kBool, false, range,
                                   BUnary{UnOp::Not, ScalarKind::Int32, std::make_unique<BExpr>(std::move(*cond))});
        exit.condition = std::move(*negated);
        exit.then_stmt = std::make_unique<BStmt>(wrap(range, BBreak{}));
        inside->push_back(wrap(range, std::move(exit)));
        inside->push_back(std::move(*inner));
        BLoop loop;
        loop.kind = LoopKind::For;
        loop.body = std::make_unique<BStmt>(wrap(range, std::move(body)));
        out.push_back(wrap(range, std::move(loop)));
        return;
    }
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    std::vector<BStmt>* none = nullptr;  // it declares nothing
    const std::size_t mark = ctx_.fn->temporaries.size();
    auto cond = bind_condition(s.condition, none);
    auto cond_cleanup = release_temporaries(mark);
    ++ctx_.fn->loop_depth;
    ++ctx_.fn->breakable_depth;
    auto body = bind_substatement(s.body.get(), s.body ? s.body->range : range);
    --ctx_.fn->loop_depth;
    --ctx_.fn->breakable_depth;
    ctx_.symbols.pop();
    if (!cond) {
        return;
    }
    BLoop loop;
    loop.kind = LoopKind::While;
    loop.condition = std::move(*cond);
    loop.condition_cleanup = std::move(cond_cleanup);
    loop.body = std::move(body);
    out.push_back(wrap(range, std::move(loop)));
}

void StatementBinder::bind_do(const ast::DoWhileStmt& s, SourceRange range, std::vector<BStmt>& out) {
    ++ctx_.fn->loop_depth;
    ++ctx_.fn->breakable_depth;
    auto body = bind_substatement(s.body.get(), s.body ? s.body->range : range);
    --ctx_.fn->loop_depth;
    --ctx_.fn->breakable_depth;
    if (!s.condition) {
        return;
    }
    const std::size_t mark = ctx_.fn->temporaries.size();
    auto cond = ctx_.expressions->bind_condition(*s.condition);
    auto cond_cleanup = release_temporaries(mark);
    if (!cond) {
        return;
    }
    BLoop loop;
    loop.kind = LoopKind::DoWhile;
    loop.condition = std::move(*cond);
    loop.condition_cleanup = std::move(cond_cleanup);
    loop.body = std::move(body);
    out.push_back(wrap(range, std::move(loop)));
}

void StatementBinder::bind_for(const ast::ForStmt& s, SourceRange range, std::vector<BStmt>& out) {
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    BBlock outer;
    std::vector<BStmt>* init_out = &outer.statements;
    if (s.init) {
        bind(*s.init, init_out);
    }
    std::optional<BExpr> cond;
    bool ok = true;
    std::size_t mark = ctx_.fn->temporaries.size();
    if (s.condition) {
        auto c = ctx_.expressions->bind_condition(*s.condition);
        ok = c != nullptr;
        if (c) {
            cond = std::move(*c);
        }
    }
    auto cond_cleanup = release_temporaries(mark);
    std::optional<BExpr> update;
    mark = ctx_.fn->temporaries.size();
    if (s.update) {
        auto u = ctx_.expressions->bind(*s.update, ExpressionBinder::Use::Statement);
        ok = ok && u != nullptr;
        if (u) {
            update = std::move(*u);
        }
    }
    auto update_cleanup = release_temporaries(mark);
    ++ctx_.fn->loop_depth;
    ++ctx_.fn->breakable_depth;
    auto body = bind_substatement(s.body.get(), s.body ? s.body->range : range);
    --ctx_.fn->loop_depth;
    --ctx_.fn->breakable_depth;
    ctx_.symbols.pop();
    if (!ok) {
        return;
    }
    BLoop loop;
    loop.kind = LoopKind::For;
    loop.condition = std::move(cond);
    loop.update = std::move(update);
    loop.condition_cleanup = std::move(cond_cleanup);
    loop.update_cleanup = std::move(update_cleanup);
    loop.body = std::move(body);
    init_out->push_back(wrap(range, std::move(loop)));
    out.push_back(wrap(range, std::move(outer)));
}

BExprPtr StatementBinder::braced_range(const ast::InitList& list, SourceRange range) {
    // `for (int x : {1, 2, 3})`: the range is a std::initializer_list<E>, E
    // deduced from the elements (all of the same type, as for `auto`).
    if (list.elements.empty()) {
        ctx_.report(DiagnosticFactory::template_deduction(range, "std::initializer_list"));
        return nullptr;
    }
    std::optional<TypeRef> element;
    for (const auto& item : list.elements) {
        // A trial: only the type matters, so nothing it reports or creates stays.
        const std::size_t mark = ctx_.fn->temporaries.size();
        BExprPtr bound;
        {
            const detail::Trial trial(ctx_.sink);
            bound = ctx_.expressions->to_rvalue(ctx_.expressions->bind(item));
        }
        ctx_.fn->temporaries.erase(ctx_.fn->temporaries.begin() + static_cast<std::ptrdiff_t>(mark),
                                   ctx_.fn->temporaries.end());
        if (!bound || (element && *element != bound->type)) {
            ctx_.report(DiagnosticFactory::template_deduction(range, "std::initializer_list"));
            return nullptr;
        }
        element = bound->type;
    }
    if (!element) {
        return nullptr;
    }
    const auto type = ctx_.templates->instantiate_library("initializer_list", {*element}, range);
    if (!type) {
        ctx_.report(DiagnosticFactory::unsupported_syntax(range, "braced list here"));
        return nullptr;
    }
    return ctx_.expressions->list_temporary(*type, list, range);
}

void StatementBinder::bind_range_for(const ast::RangeForStmt& s, SourceRange range, std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    const std::size_t mark = ctx_.fn->temporaries.size();
    const auto* list = std::get_if<ast::InitList>(&s.range_expr->node);
    auto container = list != nullptr ? braced_range(*list, s.range_expr->range) : ctx_.expressions->bind(*s.range_expr);
    if (!container) {
        drop_temporaries(mark);
        ctx_.symbols.pop();
        return;
    }
    if (types.is_record(container->type)) {
        // The range's temporaries (a returned vector, the array behind {1, 2})
        // live until the loop ends, then are destroyed ([stmt.ranged]).
        BBlock loop;
        bind_range_for_class(s, std::move(container), range, loop.statements);
        loop.cleanup = release_temporaries(mark);
        if (loop.cleanup.empty()) {
            std::ranges::move(loop.statements, std::back_inserter(out));
        } else {
            out.push_back(wrap(range, std::move(loop)));
        }
        ctx_.symbols.pop();
        return;
    }
    if (!types.is_array(container->type) || !container->lvalue) {
        ctx_.report(DiagnosticFactory::invalid_operands(s.range_expr->range, "for (:)", types.name(container->type),
                                                        std::nullopt));
        ctx_.symbols.pop();
        return;
    }
    const TypeInfo array = types.info(container->type);
    BBlock outer;
    // auto* __range = &container; for (long __i = 0; __i < N; ++__i) { T x = (*__range)[__i]; body }
    const TypeRef range_type = types.pointer_to(container->type, container->is_const);
    const bool range_const = container->is_const;
    BVar range_slot;
    range_slot.offset = ctx_.allocate_local(1);
    auto range_target = ExpressionBinder::make(range_type, true, range, range_slot);
    outer.statements.push_back(
        wrap(range, BStore{std::move(range_target),
                           ExpressionBinder::make(range_type, false, range, BAddressOf{std::move(container)})}));
    BVar index_slot;
    index_slot.offset = ctx_.allocate_local(1);
    outer.statements.push_back(wrap(range, BStore{ExpressionBinder::make(TypeTable::kLong, true, range, index_slot),
                                                  ExpressionBinder::constant(TypeTable::kLong, 0, range)}));
    auto load = [&](const BVar& v, TypeRef t) {
        return ExpressionBinder::make(t, false, range, BLoad{ExpressionBinder::make(t, true, range, v)});
    };
    BLoop loop;
    loop.kind = LoopKind::For;
    loop.condition = std::move(
        *ExpressionBinder::make(TypeTable::kBool, false, range,
                                BBinary{BinOp::Lt, ScalarKind::Int64, load(index_slot, TypeTable::kLong),
                                        ExpressionBinder::constant(TypeTable::kLong, array.count, range), 1}));
    BIncDec inc;
    inc.kind = ScalarKind::Int64;
    inc.target = ExpressionBinder::make(TypeTable::kLong, true, range, index_slot);
    loop.update = std::move(*ExpressionBinder::make(TypeTable::kLong, true, range, std::move(inc)));

    // The element: (*__range)[__i]
    BDeref whole;
    whole.cells = array.count * types.cells(array.target);
    whole.pointer = load(range_slot, range_type);
    auto array_lvalue =
        ExpressionBinder::make(types.array_of(array.target, array.count), true, range, std::move(whole));
    array_lvalue->is_const = range_const;
    BIndex idx;
    idx.base = std::move(array_lvalue);
    idx.index = load(index_slot, TypeTable::kLong);
    idx.elem_cells = types.cells(array.target);
    idx.bound = array.count;
    auto element = ExpressionBinder::make(array.target, true, range, std::move(idx));
    element->is_const = range_const;

    BBlock body;
    std::vector<BStmt>* body_out = &body.statements;
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    if (!ctx_.declarations->bind_loop_variable(s.variable, std::move(element), range, body_out)) {
        ctx_.symbols.pop();
        ctx_.symbols.pop();
        return;
    }
    ++ctx_.fn->loop_depth;
    ++ctx_.fn->breakable_depth;
    if (s.body) {
        bind(*s.body, body_out);
    }
    --ctx_.fn->loop_depth;
    --ctx_.fn->breakable_depth;
    ctx_.symbols.pop();
    ctx_.symbols.pop();
    loop.body = std::make_unique<BStmt>(wrap(range, std::move(body)));
    outer.statements.push_back(wrap(range, std::move(loop)));
    out.push_back(wrap(range, std::move(outer)));
}  // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): owned by the variant

void StatementBinder::bind_range_for_class(const ast::RangeForStmt& s, BExprPtr container, SourceRange range,
                                           std::vector<BStmt>& out) {
    // for (x : c)  ==>  auto* r = &c; for (auto b = r->begin(), e = r->end(); b != e; ++b) { T x = *b; body }
    TypeTable& types = ctx_.types;
    const TypeRef record = container->type;
    const bool is_const = container->is_const;
    const TypeRef record_ptr = types.pointer_to(record, is_const);
    if (!container->lvalue) {
        ctx_.report(
            DiagnosticFactory::invalid_operands(s.range_expr->range, "for (:)", types.name(record), std::nullopt));
        return;
    }
    BBlock outer;
    BVar range_slot;
    range_slot.offset = ctx_.allocate_local(1);
    outer.statements.push_back(
        wrap(range, BStore{ExpressionBinder::make(record_ptr, true, range, range_slot),
                           ExpressionBinder::make(record_ptr, false, range, BAddressOf{std::move(container)})}));
    auto object = [&]() {
        BDeref d;
        d.cells = types.cells(record);
        d.pointer = ExpressionBinder::make(record_ptr, false, range,
                                           BLoad{ExpressionBinder::make(record_ptr, true, range, range_slot)});
        auto e = ExpressionBinder::make(record, true, range, std::move(d));
        e->is_const = is_const;
        return e;
    };
    auto begin = ctx_.expressions->range_limit(object(), "begin", s.range_expr->range);
    auto end = ctx_.expressions->range_limit(object(), "end", s.range_expr->range);
    if (!begin || !end) {
        return;
    }
    if (types.is_record(begin->type)) {
        bind_range_for_iterators(s, std::move(begin), std::move(end), range, std::move(outer), out);
        return;
    }
    begin = ctx_.expressions->to_rvalue(std::move(begin));
    end = ctx_.expressions->to_rvalue(std::move(end));
    if (!types.is_pointer(begin->type) || begin->type != end->type) {
        ctx_.report(
            DiagnosticFactory::invalid_operands(range, "for (:)", types.name(begin->type), types.name(end->type)));
        return;
    }
    const TypeRef iterator = begin->type;
    BVar begin_slot;
    begin_slot.offset = ctx_.allocate_local(1);
    BVar end_slot;
    end_slot.offset = ctx_.allocate_local(1);
    outer.statements.push_back(
        wrap(range, BStore{ExpressionBinder::make(iterator, true, range, begin_slot), std::move(begin)}));
    outer.statements.push_back(
        wrap(range, BStore{ExpressionBinder::make(iterator, true, range, end_slot), std::move(end)}));
    auto load = [&](const BVar& v) {
        return ExpressionBinder::make(iterator, false, range, BLoad{ExpressionBinder::make(iterator, true, range, v)});
    };
    const TypeInfo it_info = types.info(iterator);
    const std::uint32_t elem_cells = std::max<std::uint32_t>(1, types.cells(it_info.target));

    BLoop loop;
    loop.kind = LoopKind::For;
    loop.condition = std::move(*ExpressionBinder::make(
        TypeTable::kBool, false, range, BBinary{BinOp::Ne, ScalarKind::Pointer, load(begin_slot), load(end_slot), 1}));
    BIncDec inc;
    inc.kind = ScalarKind::Pointer;
    inc.elem_cells = elem_cells;
    inc.target = ExpressionBinder::make(iterator, true, range, begin_slot);
    loop.update = std::move(*ExpressionBinder::make(iterator, true, range, std::move(inc)));

    BDeref current;
    current.cells = types.cells(it_info.target);
    current.pointer = load(begin_slot);
    auto element = ExpressionBinder::make(it_info.target, true, range, std::move(current));
    element->is_const = it_info.target_const;

    BBlock body;
    std::vector<BStmt>* body_out = &body.statements;
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    if (!ctx_.declarations->bind_loop_variable(s.variable, std::move(element), range, body_out)) {
        ctx_.symbols.pop();
        return;
    }
    ++ctx_.fn->loop_depth;
    ++ctx_.fn->breakable_depth;
    if (s.body) {
        bind(*s.body, body_out);
    }
    --ctx_.fn->loop_depth;
    --ctx_.fn->breakable_depth;
    ctx_.symbols.pop();
    loop.body = std::make_unique<BStmt>(wrap(range, std::move(body)));
    outer.statements.push_back(wrap(range, std::move(loop)));
    out.push_back(wrap(range, std::move(outer)));
}

void StatementBinder::bind_range_for_iterators(const ast::RangeForStmt& s, BExprPtr begin, BExprPtr end,
                                               SourceRange range, BBlock outer, std::vector<BStmt>& out) {
    // for (auto b = c.begin(), e = c.end(); b != e; ++b) { T x = *b; body }, with the operators of the iterators
    std::vector<BStmt>* outer_out = &outer.statements;
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    const auto first = ctx_.declarations->declare_hidden(std::move(begin), range, outer_out);
    const auto last = first ? ctx_.declarations->declare_hidden(std::move(end), range, outer_out) : std::nullopt;
    if (!last) {
        ctx_.symbols.pop();
        return;
    }
    const SourceRange where = s.range_expr->range;
    const auto named = [&](const std::string& name) {
        return std::make_unique<ast::Expr>(ast::Expr{where, ast::Identifier{name}});
    };
    BLoop loop;
    loop.kind = LoopKind::For;
    std::size_t mark = ctx_.fn->temporaries.size();
    auto condition = ctx_.expressions->bind_condition(
        ast::Expr{where, ast::BinaryExpr{ast::BinaryOp::Ne, named(*first), named(*last)}});
    loop.condition_cleanup = release_temporaries(mark);
    mark = ctx_.fn->temporaries.size();
    auto update = condition ? ctx_.expressions->bind(ast::Expr{where, ast::IncDecExpr{true, true, named(*first)}},
                                                     ExpressionBinder::Use::Statement)
                            : nullptr;
    loop.update_cleanup = release_temporaries(mark);
    mark = ctx_.fn->temporaries.size();
    auto element =
        update ? ctx_.expressions->bind(ast::Expr{where, ast::UnaryExpr{ast::UnaryOp::Deref, named(*first)}}) : nullptr;
    if (!element) {
        ctx_.symbols.pop();
        return;
    }
    loop.condition = std::move(*condition);
    loop.update = std::move(*update);
    BBlock body;
    std::vector<BStmt>* body_out = &body.statements;
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    const bool declared = ctx_.declarations->bind_loop_variable(s.variable, std::move(element), range, body_out);
    BBlock rest;  // what `*b` created lives as long as the variable, which can refer to it
    rest.cleanup = release_temporaries(mark);
    if (declared && s.body) {
        std::vector<BStmt>* rest_out = &rest.statements;
        ++ctx_.fn->loop_depth;
        ++ctx_.fn->breakable_depth;
        bind(*s.body, rest_out);
        --ctx_.fn->loop_depth;
        --ctx_.fn->breakable_depth;
    }
    body_out->push_back(wrap(range, std::move(rest)));
    ctx_.symbols.pop();
    ctx_.symbols.pop();
    if (!declared) {
        return;
    }
    loop.body = std::make_unique<BStmt>(wrap(range, std::move(body)));
    outer_out->push_back(wrap(range, std::move(loop)));
    out.push_back(wrap(range, std::move(outer)));
}

void StatementBinder::bind_first_return(const ast::ReturnStmt& s, SourceRange range, std::vector<BStmt>& out) {
    FunctionContext& fn = *ctx_.fn;
    fn.deduce_return = false;
    fn.deduced = true;
    const std::size_t mark = fn.temporaries.size();
    const ast::FunctionDecl* const decl = ctx_.functions[fn.function].decl;
    if (decl != nullptr && s.value && (decl->return_type.decltype_auto || !decl->declarator.parts.empty())) {
        const auto type = deduced_return(*decl, *s.value);
        if (!type) {
            fn.undeduced = true;
            return;
        }
        fn.return_type = *type;
        ctx_.functions[fn.function].return_type = *type;
        if (ctx_.types.is_record(*type)) {
            fn.result_slot = fn.frame.allocate(1);  // define_body() makes it a parameter
        }
        bind_return(s, range, out);
        return;
    }
    if (s.value &&
        (std::holds_alternative<ast::CallExpr>(s.value->node) || std::holds_alternative<ast::CastExpr>(s.value->node) ||
         std::holds_alternative<ast::ConditionalExpr>(s.value->node))) {
        // `return Cow(3);`: once it is known that it is a Cow, it is created where the caller wants it.
        const auto made = ctx_.expressions->bind_unevaluated(*s.value);
        if (!made) {
            fn.undeduced = true;
            return;
        }
        if (ctx_.types.is_record(made->type) && (!made->lvalue || made->expiring)) {
            fn.return_type = made->type;
            ctx_.functions[fn.function].return_type = made->type;
            fn.result_slot = fn.frame.allocate(1);  // define_body() makes it a parameter
            bind_return(s, range, out);
            return;
        }
    }
    BExprPtr value;
    if (s.value) {
        value = ctx_.expressions->bind(*s.value);
        if (value && !ctx_.types.is_record(value->type)) {
            value = ctx_.expressions->to_rvalue(std::move(value));
        }
        if (!value) {
            fn.undeduced = true;
            return;
        }
    }
    fn.return_type = value ? value->type : TypeTable::kVoid;
    ctx_.functions[fn.function].return_type = fn.return_type;
    if (ctx_.types.is_record(fn.return_type)) {
        fn.result_slot = fn.frame.allocate(1);  // define_body() makes it a parameter
        return_record(std::move(value), mark, range, out);
        return;
    }
    if (value && ctx_.types.is_void(value->type)) {
        // `return say(n);` returns nothing: evaluate the call, then return without a value.
        add_expression(std::exchange(value, nullptr), range, out);
    }
    add_return(std::move(value), mark, range, out);
}

std::optional<TypeRef> StatementBinder::deduced_return(const ast::FunctionDecl& decl, const ast::Expr& value) {
    TypeTable& types = ctx_.types;
    if (decl.return_type.decltype_auto) {
        const auto type = ctx_.expressions->decltype_of(value);
        return type ? std::optional(type->type) : std::nullopt;
    }
    auto bound = ctx_.expressions->bind_unevaluated(value);
    if (!bound) {
        return std::nullopt;
    }
    const bool is_const = bound->is_const || decl.return_type.is_const;
    switch (decl.declarator.parts.front().kind) {
        case ast::DeclaratorKind::Reference: return types.reference_to(bound->type, is_const);
        case ast::DeclaratorKind::RvalueReference:
            return types.reference_to(bound->type, is_const, !bound->lvalue || bound->expiring);
        default: break;
    }
    bound = ctx_.expressions->to_rvalue(std::move(bound));
    if (!types.is_pointer(bound->type)) {
        ctx_.report(DiagnosticFactory::cannot_convert(value.range, types.name(bound->type), "auto*"));
        return std::nullopt;
    }
    return bound->type;
}

void StatementBinder::add_expression(BExprPtr value, SourceRange range, std::vector<BStmt>& out) {
    out.push_back(wrap(range, BExprStmt{std::move(*value)}));
}

void StatementBinder::add_return(BExprPtr value, std::size_t mark, SourceRange range, std::vector<BStmt>& out) const {
    BReturn r;
    if (value) {
        r.value = std::move(*value);
    }
    r.cleanup = release_temporaries(mark);
    out.push_back(wrap(range, std::move(r)));
}

BExprPtr StatementBinder::result_object(SourceRange range) const {
    const FunctionContext& fn = *ctx_.fn;
    TypeTable& types = ctx_.types;
    BVar slot;
    // Every function returning a record has a result slot.
    slot.offset = *fn.result_slot;  // NOLINT(bugprone-unchecked-optional-access)
    auto pointer = ExpressionBinder::make(types.pointer_to(fn.return_type), true, range, slot);
    BDeref deref;
    deref.cells = types.cells(fn.return_type);
    deref.pointer = ExpressionBinder::make(types.pointer_to(fn.return_type), false, range, BLoad{std::move(pointer)});
    return ExpressionBinder::make(fn.return_type, true, range, std::move(deref));
}

void StatementBinder::return_record(BExprPtr value, std::size_t mark, SourceRange range, std::vector<BStmt>& out) {
    const TypeRef ret = ctx_.fn->return_type;
    // `return local;` moves the local out (it is about to be destroyed).
    if (const auto* var = std::get_if<BVar>(&value->node);
        var != nullptr && !var->global && !var->reference && value->type == ret) {
        value->expiring = true;
    }
    if (ctx_.initializers->initialize_from(result_object(range), ret, std::move(value), out)) {
        add_return(nullptr, mark, range, out);
    }
}

void StatementBinder::bind_return(const ast::ReturnStmt& s, SourceRange range, std::vector<BStmt>& out) {
    if (ctx_.fn->deduce_return) {
        bind_first_return(s, range, out);
        return;
    }
    TypeTable& types = ctx_.types;
    const FunctionContext& fn = *ctx_.fn;
    const FunctionInfo& info = ctx_.functions[fn.function];
    const TypeRef ret = fn.return_type;
    const std::size_t mark = fn.temporaries.size();
    const auto finish = [&](BExprPtr value) { add_return(std::move(value), mark, range, out); };

    if (fn.function == 0) {
        // Top-level `return`: ends the program (its value, if any, is ignored).
        if (s.value) {
            auto value = ctx_.expressions->bind(*s.value, ExpressionBinder::Use::Statement);
            if (!value) {
                return;
            }
            add_expression(std::move(value), range, out);
        }
        finish(nullptr);
        return;
    }
    if (types.is_void(ret)) {
        if (s.value) {
            auto value = ctx_.expressions->bind(*s.value, ExpressionBinder::Use::Statement);
            if (!value) {
                return;
            }
            if (!types.is_void(value->type)) {
                ctx_.report(
                    DiagnosticFactory::return_type_mismatch(range, info.display, "void", types.name(value->type)));
                return;
            }
            add_expression(std::move(value), range, out);
        }
        finish(nullptr);
        return;
    }
    if (!s.value) {
        ctx_.report(DiagnosticFactory::return_type_mismatch(range, info.display, types.name(ret), "void"));
        return;
    }
    if (types.is_reference(ret)) {
        const TypeInfo ref = types.info(ret);
        auto value = ctx_.expressions->bind(*s.value);
        if (!value) {
            return;
        }
        if (!value->lvalue || value->type != ref.target || (value->is_const && !ref.target_const)) {
            ctx_.report(DiagnosticFactory::reference_needs_lvalue(s.value->range, types.name(ret)));
            return;
        }
        auto address = ExpressionBinder::make(types.pointer_to(ref.target, ref.target_const), false, range,
                                              BAddressOf{std::move(value)});
        finish(std::move(address));
        return;
    }
    if (types.is_record(ret)) {
        // Construct the result where the caller asked for it.
        if (const auto* list = std::get_if<ast::InitList>(&s.value->node)) {
            if (ctx_.initializers->initialize_list(result_object(range), ret, *list, s.value->range, out)) {
                finish(nullptr);
            }
        } else if (bool in_place = false; auto value = ctx_.expressions->bind_result(
                                              *s.value, ret, [&] { return result_object(range); }, in_place)) {
            if (in_place) {
                add_expression(std::move(value), range, out);
                finish(nullptr);
                return;
            }
            if (fn.deduced && value->type != ret) {
                ctx_.report(DiagnosticFactory::return_type_mismatch(s.value->range, info.display, types.name(ret),
                                                                    types.name(value->type)));
                return;
            }
            return_record(std::move(value), mark, range, out);
        }
        return;
    }
    BExprPtr value;
    if (const auto* list = std::get_if<ast::InitList>(&s.value->node)) {
        if (list->elements.size() != 1) {
            ctx_.report(DiagnosticFactory::too_many_initializers(s.value->range, 1, list->elements.size()));
            return;
        }
        value = ctx_.expressions->bind_rvalue(list->elements.front());
    } else {
        value = ctx_.expressions->bind_rvalue(*s.value);
    }
    if (!value) {
        return;
    }
    if (ctx_.conversions.rank(*value, ret) == ConversionRank::None || types.is_record(value->type) ||
        (fn.deduced && value->type != ret)) {
        ctx_.report(DiagnosticFactory::return_type_mismatch(s.value->range, info.display, types.name(ret),
                                                            types.name(value->type)));
        return;
    }
    value = ctx_.conversions.convert(std::move(value), ret);
    finish(std::move(value));
}

void StatementBinder::bind_switch(const ast::SwitchStmt& s, SourceRange range, std::vector<BStmt>& out) {
    const TypeTable& types = ctx_.types;
    ctx_.symbols.push(Scope::Kind::Block, range.end);
    BBlock outer;
    std::vector<BStmt>* inside = &outer.statements;
    std::optional<BExpr> cond;
    const std::size_t mark = ctx_.fn->temporaries.size();
    if (s.condition.decl) {
        auto c = bind_condition(s.condition, inside);
        (void)c;
        Symbol* symbol = ctx_.symbols.current().find(s.condition.decl->vars.front().declarator.name);
        if (symbol != nullptr && symbol->kind == SymbolKind::Variable) {
            auto var = ctx_.expressions->variable(*symbol, s.condition.decl->vars.front().declarator.name, range);
            auto rv = ctx_.expressions->to_rvalue(std::move(var));
            cond = std::move(*rv);
        }
    } else if (s.condition.expr) {
        auto c = ctx_.expressions->bind_rvalue(*s.condition.expr);
        if (c) {
            cond = std::move(*c);
        }
    }
    if (cond && types.is_record(cond->type)) {  // an object that converts to a number
        const auto number = ctx_.expressions->convert_to(std::make_unique<BExpr>(std::move(*cond)), TypeTable::kInt);
        cond = number ? std::optional(std::move(*number)) : std::nullopt;
    }
    if (cond && !types.is_integral(cond->type) && !types.is_enum(cond->type)) {
        ctx_.report(DiagnosticFactory::cannot_convert(cond->range, types.name(cond->type), "int"));
        cond.reset();
    }
    TypeRef cond_type = TypeTable::kInt;
    if (cond) {
        cond_type = types.is_scoped_enum(cond->type) ? cond->type : ctx_.conversions.promoted(cond->type);
        auto converted = ctx_.conversions.convert(std::make_unique<BExpr>(std::move(*cond)), cond_type);
        cond = std::move(*converted);
    }

    for (const ast::Stmt& declaration : s.declarations) {  // `using enum Color;`
        bind(declaration, inside);
    }

    BSwitch node;
    node.condition_cleanup = release_temporaries(mark);
    std::set<std::int64_t> seen;
    ++ctx_.fn->breakable_depth;
    bool ok = cond.has_value();
    for (std::uint32_t i = 0; i < s.cases.size(); ++i) {
        const ast::SwitchCase& c = s.cases[i];
        if (!c.value) {
            if (node.default_section) {
                ctx_.report(DiagnosticFactory::duplicate_case(c.range, 0));
                ok = false;
            }
            node.default_section = i;
        } else {
            auto value = ctx_.expressions->bind_rvalue(*c.value);
            std::optional<std::int64_t> constant;
            if (value) {
                if (ctx_.conversions.rank(*value, cond_type) == ConversionRank::None) {
                    ctx_.report(DiagnosticFactory::cannot_convert(c.value->range, types.name(value->type),
                                                                  types.name(cond_type)));
                    ok = false;
                } else {
                    value = ctx_.conversions.convert(std::move(value), cond_type);
                    constant = ctx_.constants.integer(*value);
                    if (!constant) {
                        ctx_.report(DiagnosticFactory::not_constant(c.value->range));
                        ok = false;
                    }
                }
            } else {
                ok = false;
            }
            if (constant) {
                if (!seen.insert(*constant).second) {
                    ctx_.report(DiagnosticFactory::duplicate_case(c.value->range, *constant));
                    ok = false;
                }
                node.labels.emplace_back(*constant, i);
            }
        }
        std::vector<BStmt> section;
        bind_statements(c.statements, section);
        node.sections.push_back(std::move(section));
    }
    --ctx_.fn->breakable_depth;
    ctx_.symbols.pop();
    if (!ok || !cond) {
        return;
    }
    node.condition = std::move(*cond);
    const bool declares = !outer.statements.empty();
    (declares ? *inside : out).push_back(wrap(range, std::move(node)));
    if (declares) {
        out.push_back(wrap(range, std::move(outer)));
    }
}

void StatementBinder::bind_static_assert(const ast::StaticAssert& s, SourceRange range) {
    if (!s.condition) {
        return;
    }
    auto cond = ctx_.expressions->bind_condition(*s.condition);
    if (!cond) {
        return;
    }
    auto value = ctx_.constants.integer(*cond);
    if (!value) {
        ctx_.report(DiagnosticFactory::not_constant(s.condition->range));
        return;
    }
    if (*value == 0) {
        ctx_.report(DiagnosticFactory::static_assertion_failed(range, s.message));
    }
}

// =============================================================================
// Exceptions
// =============================================================================

void StatementBinder::bind_throw(const ast::ThrowStmt& s, SourceRange range, std::vector<BStmt>& out) {
    TypeTable& types = ctx_.types;
    ctx_.program.functions[ctx_.fn->function].throws = true;
    if (!s.value) {
        out.push_back(wrap(range, BThrow{}));  // `throw;`
        return;
    }
    const std::size_t temps_mark = ctx_.fn->temporaries.size();
    auto value = ctx_.expressions->bind(*s.value);
    if (!value) {
        drop_temporaries(temps_mark);
        return;
    }
    if (!types.is_record(value->type)) {
        value = ctx_.expressions->to_rvalue(std::move(value));  // arrays decay: `throw "text"` throws a pointer
    }
    const TypeRef type = value->type;
    if (types.is_void(type) || types.kind(type) == TypeKind::Nullptr ||
        (types.is_record(type) && types.record(type).is_abstract)) {
        ctx_.report(DiagnosticFactory::unsupported_type(value->range, types.name(type)));
        drop_temporaries(temps_mark);
        return;
    }
    // The exception object: a heap copy of the value, alive until handled.
    BNew node;
    node.elem_cells = std::max<std::uint32_t>(1, types.cells(type));
    BThrow t;
    t.thrown = ctx_.declarations->thrown_index(type);
    if (types.is_record(type)) {
        node.record = types.info(type).decl;
        const std::uint32_t slot = ctx_.allocate_local(1);
        BVar pointer;
        pointer.offset = slot;
        const TypeRef pointer_type = types.pointer_to(type);
        out.push_back(wrap(range, BStore{ExpressionBinder::make(pointer_type, true, range, pointer),
                                         ExpressionBinder::make(pointer_type, false, range, std::move(node))}));
        auto loaded = ExpressionBinder::make(pointer_type, false, range,
                                             BLoad{ExpressionBinder::make(pointer_type, true, range, pointer)});
        BDeref deref;
        deref.cells = types.cells(type);
        deref.pointer = std::move(loaded);
        auto object = ExpressionBinder::make(type, true, range, std::move(deref));
        if (!ctx_.initializers->initialize_from(std::move(object), type, std::move(value), out)) {
            drop_temporaries(temps_mark);
            return;
        }
        t.object = ExpressionBinder::make(pointer_type, false, range,
                                          BLoad{ExpressionBinder::make(pointer_type, true, range, pointer)});
    } else {
        node.scalar_init = std::move(value);
        t.object = ExpressionBinder::make(types.pointer_to(type), false, range, std::move(node));
    }
    for (auto& cleanup : release_temporaries(temps_mark)) {
        out.push_back(std::move(cleanup));
    }
    out.push_back(wrap(range, std::move(t)));
}

void StatementBinder::bind_try(const ast::TryStmt& s, SourceRange range, std::vector<BStmt>& out) {
    BTry t;
    t.body = bind_substatement(s.body.get(), s.body->range);
    t.table = static_cast<std::uint32_t>(ctx_.program.catch_tables.size());
    ctx_.program.catch_tables.emplace_back();
    for (const auto& clause : s.catches) {
        auto handler = bind_catch(clause, t.table);
        if (!handler) {
            return;
        }
        t.handlers.push_back(std::move(*handler));
    }
    out.push_back(wrap(range, std::move(t)));
}

std::optional<BStmt> StatementBinder::bind_catch(const ast::CatchClause& clause, std::uint32_t table) {
    TypeTable& types = ctx_.types;
    CatchClauseInfo info;
    BBlock handling;  // its cleanup ends the handling of the exception
    handling.cleanup.push_back(wrap(clause.range, BEndCatch{}));
    ctx_.symbols.push(Scope::Kind::Block, clause.range.end);
    bool ok = true;
    std::vector<BStmt>* current = &handling.statements;
    if (!clause.param) {
        info.catch_all = true;
    } else {
        const ast::Param& param = *clause.param;
        auto resolved = ctx_.type_resolver->resolve(param.type, param.declarator);
        ok = resolved.has_value() && !resolved->is_auto;
        if (ok) {
            const bool reference = types.is_reference(resolved->type);
            const TypeRef object_type = reference ? types.info(resolved->type).target : resolved->type;
            const bool is_const = reference ? types.info(resolved->type).target_const : resolved->is_const;
            info.type = object_type;
            if (types.is_void(object_type) || types.is_array(object_type) ||
                (!reference && types.is_record(object_type) && types.record(object_type).is_abstract)) {
                ctx_.report(DiagnosticFactory::unsupported_type(param.range, types.name(object_type)));
                ok = false;
            }
            if (ok && !param.declarator.name.empty()) {
                // The handled object, adjusted to the caught class when it is a base.
                const TypeRef pointer_type = types.pointer_to(object_type, is_const);
                BIntrinsic caught;
                caught.which = static_cast<std::uint8_t>(Intrinsic::Caught);
                auto pointer = ExpressionBinder::make(pointer_type, false, param.range, std::move(caught));
                Symbol symbol;
                symbol.kind = SymbolKind::Variable;
                symbol.range = param.declarator.range;
                symbol.type = object_type;
                symbol.is_const = is_const;
                if (reference) {
                    symbol.reference = true;
                    symbol.offset = ctx_.allocate_local(1);
                    BVar slot;
                    slot.offset = symbol.offset;
                    current->push_back(wrap(
                        param.range,
                        BStore{ExpressionBinder::make(pointer_type, true, param.range, slot), std::move(pointer)}));
                } else {
                    const std::uint32_t cells = std::max<std::uint32_t>(1, types.cells(object_type));
                    symbol.offset = ctx_.allocate_local(cells);
                    BVar slot;
                    slot.offset = symbol.offset;
                    slot.cells = cells;
                    slot.name = param.declarator.name;
                    BDeref deref;
                    deref.cells = types.cells(object_type);
                    deref.pointer = std::move(pointer);
                    auto source = ExpressionBinder::make(object_type, true, param.range, std::move(deref));
                    source->is_const = is_const;
                    if (!types.is_record(object_type)) {
                        source = ctx_.expressions->to_rvalue(std::move(source));
                    }
                    ok =
                        ctx_.initializers->initialize_from(ExpressionBinder::make(object_type, true, param.range, slot),
                                                           object_type, std::move(source), *current);
                    if (ok && ctx_.initializers->needs_destruction(object_type)) {
                        BBlock scope;
                        ctx_.initializers->destroy(ExpressionBinder::make(object_type, true, param.range, slot),
                                                   object_type, scope.cleanup);
                        current->push_back(wrap(param.range, std::move(scope)));
                        current = &std::get<BBlock>(current->back().node).statements;
                    }
                }
                ctx_.symbols.current().add(param.declarator.name, symbol);
                ctx_.program.functions[ctx_.fn->function].locals.push_back(
                    LocalDebug{param.declarator.name, symbol.offset, object_type, reference,
                               SourceRange{param.declarator.range.begin, clause.range.end}});
            }
        }
    }
    if (ok) {
        if (const auto* block = std::get_if<ast::Block>(&clause.body->node)) {
            for (const auto& inner : block->statements) {
                bind(inner, current);
            }
        }
    }
    ctx_.symbols.pop();
    if (!ok) {
        return std::nullopt;
    }
    ctx_.program.catch_tables[table].push_back(std::move(info));
    return wrap(clause.range, std::move(handling));
}

}  // namespace cppi::sema
