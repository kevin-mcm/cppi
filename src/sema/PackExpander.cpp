/// @file PackExpander.cpp
/// @brief Implementation of PackExpander.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/PackExpander.hpp"

#include "sema/OperatorText.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/Overloaded.hpp"

#include <algorithm>
#include <utility>

namespace cppi::sema {

using detail::DiagnosticFactory;

namespace {

/// What `item...` names, or null if it is not a pattern.
template <class Item>
const std::vector<std::string>* marked(const Item& item) {
    return item.expands.empty() ? nullptr : &item.expands;
}

/// One repetition of a pattern marked in its `expands`.
template <class Item>
Item unmarked(const Item& item) {
    Item copy = item;
    copy.expands.clear();
    return copy;
}

/// Where it is, for messages.
SourceRange range_of(const ast::TypeDesc& desc) {
    return desc.spec.range;
}
template <class Item>
SourceRange range_of(const Item& item) {
    return item.range;
}

ast::Expr binary(ast::BinaryOp op, ast::Expr lhs, ast::Expr rhs, SourceRange range) {
    ast::BinaryExpr node;
    node.op = op;
    node.lhs = std::make_unique<ast::Expr>(std::move(lhs));
    node.rhs = std::make_unique<ast::Expr>(std::move(rhs));
    return ast::Expr{range, std::move(node), true};
}

}  // namespace

std::string PackExpander::element(std::string_view name, std::size_t index) {
    return std::string(name) + "[" + std::to_string(index) + "]";
}

PackExpander::Times PackExpander::times(const std::vector<std::string>& names, SourceRange range) {
    std::optional<std::size_t> size;
    bool inner = false;
    for (const std::string& name : names) {
        const auto pack = packs_.find(name);
        if (pack == packs_.end()) {
            continue;
        }
        const std::optional<std::size_t> count = pack->second;
        if (!count) {
            inner = true;
            continue;
        }
        if (size && *size != *count) {
            ctx_.report(DiagnosticFactory::pack_sizes_differ(range, *size, *count));
            return {};
        }
        size = count;
    }
    if (inner && size) {
        ctx_.report(DiagnosticFactory::unsupported_syntax(range, "packs of two templates in the same expansion"));
        return {};
    }
    if (!inner && !size) {
        ctx_.report(DiagnosticFactory::nothing_to_expand(range));
        return {};
    }
    return {inner, size.value_or(0)};
}

bool PackExpander::names_pack(const std::vector<std::string>& names) const {
    return std::ranges::any_of(names, [&](const std::string& name) { return packs_.contains(name); });
}

template <class Item, class Names, class Strip>
void PackExpander::repeat(std::vector<Item>& items, Names names_of, Strip strip) {
    if (std::ranges::none_of(items, [&](const Item& item) { return names_of(item) != nullptr; })) {
        for (Item& item : items) {
            visit(item);
        }
        return;
    }
    std::vector<Item> out;
    for (Item& item : items) {
        const std::vector<std::string>* const names = names_of(item);
        const Times repetitions = names != nullptr ? times(*names, range_of(item)) : Times{true};
        if (repetitions.keep) {
            visit(item);
            out.push_back(std::move(item));
            continue;
        }
        const auto outer = element_;
        for (std::size_t i = 0; i < repetitions.count; ++i) {
            element_ = i;
            out.push_back(strip(item));
            visit(out.back());
        }
        element_ = outer;
    }
    items = std::move(out);
}

void PackExpander::rename(std::string& name, SourceRange range) {
    const auto pack = packs_.find(name);
    if (pack == packs_.end() || !pack->second) {
        return;
    }
    if (!element_) {
        ctx_.report(DiagnosticFactory::pack_not_expanded(range, name));
        return;
    }
    name = element(name, *element_);
}

void PackExpander::rename_scope(std::vector<std::string>& scope, std::shared_ptr<ast::TypeSpec>& scope_class,
                                SourceRange range) {
    if (scope_class) {
        visit(scope_class);
    } else if (!scope.empty()) {
        rename(scope.front(), range);
    }
}

// =============================================================================
// Types
// =============================================================================

template <class Node>
void PackExpander::visit(ast::NodePtr<Node>& node) {
    if (node) {
        visit(*node);
    }
}

template <class Node>
void PackExpander::visit(std::shared_ptr<Node>& node) {
    if (node) {
        node = std::make_shared<Node>(*node);
        visit(*node);
    }
}

void PackExpander::visit(ast::TypeSpec& spec) {
    rename_scope(spec.scope, spec.scope_class, spec.range);
    if (spec.scope.empty() && !spec.decltype_of) {
        rename(spec.name, spec.range);
    }
    visit(spec.auto_constraint);
    spec.empty_args = spec.empty_args || !spec.template_args.empty();  // `Row<Ts...>` can be `Row<>`
    visit(spec.template_args);
    spec.empty_args = spec.empty_args && spec.template_args.empty();
    visit(spec.decltype_of);
}

void PackExpander::visit(ast::Declarator& declarator, SourceRange range) {
    rename_scope(declarator.scope, declarator.scope_class, range);
    for (ast::DeclaratorPart& part : declarator.parts) {
        visit(part.size);
        visit(part.params);
    }
    if (declarator.arguments) {
        visit(*declarator.arguments);
    }
}

void PackExpander::visit(ast::TypeDesc& desc) {
    visit(desc.spec);
    visit(desc.declarator, desc.spec.range);
    visit(desc.value);
    visit(desc.value_reading);
}

void PackExpander::visit(std::vector<ast::TypeDesc>& list) {
    repeat(list, marked<ast::TypeDesc>, unmarked<ast::TypeDesc>);
}

// =============================================================================
// Expressions
// =============================================================================

void PackExpander::visit(std::vector<ast::Expr>& list) {
    repeat(
        list,
        [](const ast::Expr& e) {
            const auto* const pattern = std::get_if<ast::PackExpansion>(&e.node);
            return pattern != nullptr ? &pattern->names : nullptr;
        },
        [](const ast::Expr& e) { return *std::get<ast::PackExpansion>(e.node).pattern; });
}

void PackExpander::visit(ast::Expr& expr) {
    if (auto* const folded = std::get_if<ast::FoldExpr>(&expr.node)) {
        expr = fold(*folded, expr.range);
        return;
    }
    if (const auto* const size = std::get_if<ast::SizeofExpr>(&expr.node); size != nullptr && !size->pack.empty()) {
        const Times elements = times({size->pack}, expr.range);
        if (!elements.keep) {
            const auto count = static_cast<std::int64_t>(elements.count);
            expr.node = ast::IntLiteral{count, std::to_string(count), false, true, false, true, std::nullopt};
        }
        return;
    }
    const SourceRange range = expr.range;
    std::visit(detail::Overloaded{
                   [&](ast::Identifier& id) {
                       rename_scope(id.scope, id.scope_class, range);
                       if (id.scope.empty()) {
                           rename(id.name, range);
                       }
                   },
                   [&](ast::CallExpr& c) {
                       rename_scope(c.scope, c.scope_class, c.callee_range);
                       if (c.scope.empty()) {
                           rename(c.callee, c.callee_range);
                       }
                       visit(c.callee_expr);
                       c.empty_args = c.empty_args || !c.template_args.empty();  // `Row<Ts...>` can be `Row<>`
                       visit(c.template_args);
                       c.empty_args = c.empty_args && c.template_args.empty();
                       visit(c.args);
                   },
                   [&](ast::UnaryExpr& u) { visit(u.operand); },
                   [&](ast::BinaryExpr& b) {
                       visit(b.lhs);
                       visit(b.rhs);
                   },
                   [&](ast::AssignExpr& a) {
                       visit(a.lhs);
                       visit(a.rhs);
                   },
                   [&](ast::IncDecExpr& i) { visit(i.operand); },
                   [&](ast::ConditionalExpr& c) {
                       visit(c.condition);
                       visit(c.then_expr);
                       visit(c.else_expr);
                   },
                   [&](ast::SubscriptExpr& s) {
                       visit(s.base);
                       visit(s.index);
                       for (ast::ExprPtr& index : s.more) {
                           visit(index);
                       }
                   },
                   [&](ast::MemberExpr& m) {
                       visit(m.base);
                       visit(m.template_args);
                   },
                   [&](ast::CastExpr& c) {
                       visit(c.type);
                       visit(c.operand);
                   },
                   [&](ast::SizeofExpr& s) {
                       if (s.type) {
                           visit(*s.type);
                       }
                       visit(s.operand);
                   },
                   [&](ast::InitList& l) { visit(l.elements); },
                   [&](ast::NewExpr& n) {
                       visit(n.type);
                       visit(n.array_size);
                       visit(n.args);
                       if (n.list) {
                           visit(n.list->elements);
                       }
                   },
                   [&](ast::DeleteExpr& d) { visit(d.operand); }, [&](ast::LambdaExpr& l) { visit(l); },
                   [&](ast::RequiresExpr& r) { visit(r); },
                   [&](ast::PackExpansion& e) { visit(e.pattern); },  // of a template inside this one
                   [](auto&) {},                                      // literals
               },
               expr.node);
}

ast::Expr PackExpander::fold(ast::FoldExpr& expr, SourceRange range) {
    // `(pack op ...)`, `(pack op ... op first)` go from right to left; the other two, from left to right.
    const bool from_right = !expr.right || (expr.left && !names_pack(expr.right_names));
    ast::ExprPtr& pattern = from_right ? expr.left : expr.right;
    ast::ExprPtr& first = from_right ? expr.right : expr.left;
    const Times elements = times(from_right ? expr.left_names : expr.right_names, range);
    if (elements.keep) {
        visit(pattern);
        visit(first);
        return ast::Expr{range, std::move(expr)};
    }
    std::vector<ast::Expr> values;
    const auto outer = element_;
    for (std::size_t i = 0; i < elements.count; ++i) {
        element_ = i;
        values.push_back(*pattern);
        visit(values.back());
    }
    element_ = outer;
    if (from_right) {
        std::ranges::reverse(values);
    }
    std::optional<ast::Expr> result;
    if (first) {
        visit(*first);
        result = std::move(*first);
    }
    for (ast::Expr& value : values) {
        if (!result) {
            result = std::move(value);
        } else if (from_right) {
            result = binary(expr.op, std::move(value), std::move(*result), range);
        } else {
            result = binary(expr.op, std::move(*result), std::move(value), range);
        }
    }
    if (result) {
        return std::move(*result);
    }
    // No elements: only these three have a value.
    if (expr.op == ast::BinaryOp::LogicalAnd || expr.op == ast::BinaryOp::LogicalOr) {
        return ast::Expr{range, ast::BoolLiteral{expr.op == ast::BinaryOp::LogicalAnd}};
    }
    ast::IntLiteral zero;
    zero.text = "0";
    if (expr.op != ast::BinaryOp::Comma) {
        ctx_.report(DiagnosticFactory::empty_fold(range, std::string(OperatorText::of(expr.op))));
        return ast::Expr{range, std::move(zero)};
    }
    ast::CastExpr nothing;  // `(void)0`
    nothing.type.spec.name = "void";
    nothing.type.spec.range = range;
    nothing.operand = std::make_unique<ast::Expr>(ast::Expr{range, std::move(zero)});
    return ast::Expr{range, std::move(nothing)};
}

void PackExpander::visit(ast::LambdaExpr& lambda) {
    // `[xs...]`, `[...ys = xs]`: a capture for each element.
    std::vector<ast::LambdaCapture> captures;
    std::map<std::string, std::optional<std::size_t>, std::less<>> made;  // its own packs: for its body
    for (ast::LambdaCapture& capture : lambda.captures) {
        const Times repetitions = capture.expands.empty() ? Times{true} : times(capture.expands, capture.range);
        if (repetitions.keep) {
            if (capture.init) {
                visit(capture.init);
            } else if (capture.expands.empty()) {
                rename(capture.name, capture.range);
            }
            if (capture.init && !capture.expands.empty()) {
                made[capture.name] = std::nullopt;
            }
            captures.push_back(std::move(capture));
            continue;
        }
        const auto outer = element_;
        for (std::size_t i = 0; i < repetitions.count; ++i) {
            element_ = i;
            captures.push_back(unmarked(capture));
            captures.back().name = element(capture.name, i);
            visit(captures.back().init);
        }
        element_ = outer;
        if (capture.init) {
            made[capture.name] = repetitions.count;
        }
    }
    lambda.captures = std::move(captures);
    const auto outside = packs_;
    const auto outside_objects = objects_;
    for (const auto& [name, size] : made) {
        packs_[name] = size;
        objects_.insert(name);
    }
    visit(lambda.function);
    packs_ = outside;
    objects_ = outside_objects;
}

void PackExpander::visit(ast::RequiresExpr& expr) {
    const auto outside = packs_;
    std::vector<ast::Param> params;
    params.reserve(expr.params.size());
    for (const auto& param : expr.params) {
        params.push_back(*param);
    }
    visit(params, false);
    expr.params.clear();
    for (ast::Param& param : params) {
        expr.params.push_back(std::make_shared<ast::Param>(std::move(param)));
    }
    for (ast::Requirement& requirement : expr.requirements) {
        visit(requirement.expr);
        if (requirement.constraint) {
            visit(*requirement.constraint);
        }
        if (requirement.type) {
            visit(*requirement.type);
        }
    }
    packs_ = outside;
}

// =============================================================================
// Statements
// =============================================================================

void PackExpander::visit(ast::VarDeclarator& var) {
    visit(var.declarator, var.range);
    visit(var.init);
    visit(var.args);
}

void PackExpander::visit(ast::DeclStmt& decl) {
    visit(decl.type);
    for (ast::VarDeclarator& var : decl.vars) {
        visit(var);
        hide(var.declarator.name);
        for (const std::string& name : var.declarator.bindings) {
            hide(name);
        }
    }
}

void PackExpander::visit(ast::Condition& condition) {
    visit(condition.decl);
    visit(condition.expr);
}

void PackExpander::visit(ast::Stmt& stmt) {
    if (const auto* const fn = std::get_if<ast::FunctionDef>(&stmt.node); fn != nullptr && fn->decl.object_reading) {
        // `T t(xs...);` defines an object, also when there are no elements.
        const bool object = std::ranges::any_of(fn->decl.params, [&](const ast::Param& param) {
            return std::ranges::any_of(param.expands, [&](const std::string& name) { return objects_.contains(name); });
        });
        if (object) {
            ast::DeclStmt decl = *fn->decl.object_reading;
            stmt.node = std::move(decl);
        }
    }
    const auto scoped = [&](auto inside) {  // what is declared in it ends with it
        const auto outside = packs_;
        inside();
        packs_ = outside;
    };
    std::visit(detail::Overloaded{
                   [&](ast::ExprStmt& s) { visit(s.expr); },
                   [&](ast::DeclStmt& s) { visit(s); },
                   [&](ast::Block& s) {
                       scoped([&] {
                           for (ast::Stmt& inner : s.statements) {
                               visit(inner);
                           }
                       });
                   },
                   [&](ast::IfStmt& s) {
                       scoped([&] {
                           visit(s.condition);
                           visit(s.then_stmt);
                           visit(s.else_stmt);
                       });
                   },
                   [&](ast::WhileStmt& s) {
                       scoped([&] {
                           visit(s.condition);
                           visit(s.body);
                       });
                   },
                   [&](ast::DoWhileStmt& s) {
                       visit(s.body);
                       visit(s.condition);
                   },
                   [&](ast::ForStmt& s) {
                       scoped([&] {
                           visit(s.init);
                           visit(s.condition);
                           visit(s.update);
                           visit(s.body);
                       });
                   },
                   [&](ast::RangeForStmt& s) {
                       visit(s.range_expr);
                       scoped([&] {
                           visit(s.variable);
                           visit(s.body);
                       });
                   },
                   [&](ast::ReturnStmt& s) { visit(s.value); },
                   [&](ast::ThrowStmt& s) { visit(s.value); },
                   [&](ast::TryStmt& s) {
                       visit(s.body);
                       for (ast::CatchClause& clause : s.catches) {
                           scoped([&] {
                               if (clause.param) {
                                   visit(clause.param->type);
                                   visit(clause.param->declarator, clause.param->range);
                                   hide(clause.param->declarator.name);
                               }
                               visit(clause.body);
                           });
                       }
                   },
                   [&](ast::SwitchStmt& s) {
                       scoped([&] {
                           visit(s.condition);
                           for (ast::Stmt& inner : s.declarations) {
                               visit(inner);
                           }
                           for (ast::SwitchCase& one : s.cases) {
                               visit(one.value);
                               for (ast::Stmt& inner : one.statements) {
                                   visit(inner);
                               }
                           }
                       });
                   },
                   [&](ast::StaticAssert& s) { visit(s.condition); },
                   [&](ast::FunctionDef& s) { visit(s.decl); },
                   [&](ast::RecordDef& s) { visit(s); },
                   [&](ast::EnumDef& s) {
                       if (s.base) {
                           visit(*s.base);
                       }
                       for (ast::Enumerator& one : s.enumerators) {
                           visit(one.value);
                       }
                   },
                   [&](ast::AliasDecl& s) { visit(s.type); },
                   [&](ast::TemplateDecl& s) { visit(s); },
                   [&](ast::ConceptDef& s) { visit(s.constraint); },
                   [](auto&) {},  // without names to replace
               },
               stmt.node);
}

// =============================================================================
// Declarations
// =============================================================================

void PackExpander::expand(ast::FunctionDecl& function) {
    visit(function, true);
}

void PackExpander::visit(std::vector<ast::Param>& params, bool own_autos) {
    std::vector<ast::Param> out;
    std::size_t next_auto = 0;
    for (ast::Param& param : params) {
        const std::string name = param.declarator.name;
        std::vector<std::string> names = param.expands;
        const bool is_auto = param.type.name == "auto";
        if (is_auto) {  // `auto... xs` of a lambda: see TemplateInfo::generic_lambda
            names = {"auto#" + std::to_string(next_auto++)};
        }
        const bool later = is_auto && !own_autos;  // a lambda inside the template
        const Times repetitions = !param.is_pack || later ? Times{true} : times(names, param.range);
        const auto expanded = [&](ast::Param one) {
            visit(one.type);
            visit(one.declarator, one.range);
            visit(one.default_value);
            out.push_back(std::move(one));
        };
        if (repetitions.keep) {
            const bool is_pack = param.is_pack;
            expanded(std::move(param));
            hide(name);
            if (is_pack && !name.empty()) {
                packs_[name] = std::nullopt;
            }
            continue;
        }
        const auto outer = element_;
        for (std::size_t i = 0; i < repetitions.count; ++i) {
            element_ = i;
            ast::Param one = unmarked(param);
            one.is_pack = false;
            one.declarator.name = name.empty() ? name : element(name, i);
            expanded(std::move(one));
        }
        element_ = outer;
        if (!name.empty()) {
            packs_[name] = repetitions.count;
            objects_.insert(name);
        }
    }
    params = std::move(out);
}

void PackExpander::visit(ast::FunctionDecl& function, bool own_autos) {
    const auto outside = packs_;
    const auto outside_objects = objects_;
    rename_scope(function.scope, function.scope_class, function.declarator.range);
    visit(function.template_params);
    visit(function.params, own_autos);
    visit(function.return_type);
    visit(function.declarator, function.declarator.range);
    visit(function.requires_clause);
    repeat(function.inits, marked<ast::MemberInit>, unmarked<ast::MemberInit>);
    visit(function.body);
    visit(function.object_reading);
    packs_ = outside;
    objects_ = outside_objects;
}

void PackExpander::visit(ast::MemberInit& init) {
    rename(init.name, init.range);  // `Skills(skills)...`
    visit(init.type);
    visit(init.args);
}

void PackExpander::visit(std::vector<ast::TemplateParam>& params) {
    for (ast::TemplateParam& param : params) {
        if (param.default_type) {
            visit(*param.default_type);
        }
        if (param.constraint) {
            visit(*param.constraint);
        }
        hide(param.name);
        if (param.is_pack) {
            packs_[param.name] = std::nullopt;
        }
    }
}

void PackExpander::visit(ast::TemplateDecl& decl) {
    const auto outside = packs_;
    visit(decl.params);
    visit(decl.requires_clause);
    visit(decl.inner);
    packs_ = outside;
}

void PackExpander::visit(ast::RecordDef& record) {
    if (record.arguments) {
        visit(*record.arguments);
    }
    repeat(record.bases, marked<ast::BaseSpec>, unmarked<ast::BaseSpec>);
    for (ast::MemberType& type : record.types) {
        visit(type.declaration);
    }
    for (ast::FieldDecl& field : record.fields) {
        visit(field.type);
        for (ast::VarDeclarator& var : field.vars) {
            visit(var);
        }
    }
    for (ast::FunctionDecl& method : record.methods) {
        visit(method);
    }
    for (ast::MethodTemplate& method : record.method_templates) {
        const auto outside = packs_;
        visit(method.params);
        visit(method.requires_clause);
        visit(method.decl);
        packs_ = outside;
    }
    for (ast::FriendDecl& one : record.friends) {
        if (one.type) {
            visit(*one.type);
        }
        visit(one.declaration);
    }
    // `using Skills::operator()...;`: the grammar has no place for its `...` (see GrammarGaps).
    repeat(
        record.usings,
        [&](const ast::MemberUsing& u) {
            return !u.scope_class && !u.scope.empty() && packs_.contains(u.scope.front()) ? &u.scope : nullptr;
        },
        [](const ast::MemberUsing& u) { return u; });
}

}  // namespace cppi::sema
