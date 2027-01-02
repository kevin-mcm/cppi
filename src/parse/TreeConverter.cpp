/// @file TreeConverter.cpp
/// @brief Implementation of TreeConverter.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "parse/TreeConverter.hpp"

#include "parse/EscapeDecoder.hpp"
#include "parse/FeatureScanner.hpp"
#include "parse/IntegerLiteralParser.hpp"
#include "parse/NodeFeatureMap.hpp"
#include "parse/TreeSitterUtils.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/NumberFormat.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

namespace cppi::parse {

namespace {

TSNode field(TSNode node, const char* name) noexcept {
    return ts_node_child_by_field_name(node, name, static_cast<std::uint32_t>(std::strlen(name)));
}

bool has_field(TSNode node, const char* name) noexcept {
    return !ts_node_is_null(field(node, name));
}

/// Named children that are not comments.
std::vector<TSNode> named_children(TSNode node) {
    std::vector<TSNode> out;
    const std::uint32_t count = ts_node_named_child_count(node);
    out.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const TSNode child = ts_node_named_child(node, i);
        if (!is_comment(child)) {
            out.push_back(child);
        }
    }
    return out;
}

/// Every child (named or not) with the given field name, in order.
std::vector<TSNode> children_with_field(TSNode node, std::string_view name) {
    std::vector<TSNode> out;
    const std::uint32_t count = ts_node_child_count(node);
    for (std::uint32_t i = 0; i < count; ++i) {
        const char* field_name = ts_node_field_name_for_child(node, i);
        if (field_name != nullptr && name == field_name) {
            out.push_back(ts_node_child(node, i));
        }
    }
    return out;
}

/// True if any direct child (named or anonymous) has kind `kind`.
bool has_child_kind(TSNode node, std::string_view kind) noexcept {
    const std::uint32_t count = ts_node_child_count(node);
    for (std::uint32_t i = 0; i < count; ++i) {
        if (kind_of(ts_node_child(node, i)) == kind) {
            return true;
        }
    }
    return false;
}

/// Where the number that `spelling` begins with ends: 3 in `100us`, 4 in `0x1F_km`.
std::size_t end_of_number(std::string_view spelling) noexcept {
    const auto is = [](char c, std::string_view any) { return any.find(c) != std::string_view::npos; };
    const bool hex = spelling.size() > 1 && spelling[0] == '0' && is(spelling[1], "xX");
    const bool binary = spelling.size() > 1 && spelling[0] == '0' && is(spelling[1], "bB");
    std::size_t i = hex || binary ? 2 : 0;
    while (i < spelling.size()) {
        if (is(spelling[i], hex ? "pP" : "eE")) {  // an exponent: 1e3, 1e-3
            const std::size_t digits = i + 1 < spelling.size() && is(spelling[i + 1], "+-") ? i + 2 : i + 1;
            if (digits < spelling.size() && is(spelling[digits], "0123456789")) {
                i = digits;
                continue;
            }
        }
        if (!is(spelling[i], hex ? "0123456789abcdefABCDEF.'" : "0123456789.'")) {
            break;
        }
        ++i;
    }
    return i;
}

std::optional<ast::BinaryOp> binary_op(std::string_view op) noexcept {
    using ast::BinaryOp;
    if (op == "+") return BinaryOp::Add;
    if (op == "-") return BinaryOp::Sub;
    if (op == "*") return BinaryOp::Mul;
    if (op == "/") return BinaryOp::Div;
    if (op == "%") return BinaryOp::Mod;
    if (op == "<<") return BinaryOp::Shl;
    if (op == ">>") return BinaryOp::Shr;
    if (op == "&" || op == "bitand") return BinaryOp::BitAnd;
    if (op == "|" || op == "bitor") return BinaryOp::BitOr;
    if (op == "^" || op == "xor") return BinaryOp::BitXor;
    if (op == "&&" || op == "and") return BinaryOp::LogicalAnd;
    if (op == "||" || op == "or") return BinaryOp::LogicalOr;
    if (op == "==") return BinaryOp::Eq;
    if (op == "!=" || op == "not_eq") return BinaryOp::Ne;
    if (op == "<") return BinaryOp::Lt;
    if (op == ">") return BinaryOp::Gt;
    if (op == "<=") return BinaryOp::Le;
    if (op == ">=") return BinaryOp::Ge;
    if (op == "<=>") return BinaryOp::ThreeWay;
    return std::nullopt;
}

std::optional<ast::BinaryOp> compound_assign_op(std::string_view op) noexcept {
    if (op.size() < 2 || op.back() != '=') {
        return std::nullopt;
    }
    if (op == "and_eq") return ast::BinaryOp::BitAnd;
    if (op == "or_eq") return ast::BinaryOp::BitOr;
    if (op == "xor_eq") return ast::BinaryOp::BitXor;
    return binary_op(op.substr(0, op.size() - 1));
}

std::string collapse_spaces(std::string_view text) {
    std::string out;
    bool space = false;
    for (const char c : text) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            space = !out.empty();
            continue;
        }
        if (space) {
            out.push_back(' ');
            space = false;
        }
        out.push_back(c);
    }
    return out;
}

ast::Access access_from(std::string_view text) noexcept {
    if (text == "public") {
        return ast::Access::Public;
    }
    return text == "protected" ? ast::Access::Protected : ast::Access::Private;
}

bool is_name_kind(std::string_view kind) noexcept {
    return kind == "identifier" || kind == "field_identifier" || kind == "type_identifier" ||
           kind == "namespace_identifier";
}

/// True for `struct P ...`, `class P ...` and `enum P ...`, with their members or without them.
bool is_type_definition(TSNode node) noexcept {
    const std::string_view kind = kind_of(node);
    return kind == "struct_specifier" || kind == "class_specifier" || kind == "enum_specifier";
}

/// A name for a type written without one: no other type has it, and no program can write it.
std::string unnamed(TSNode type) {
    const SourceLocation at = range_of(type).begin;
    return "<unnamed type at " + std::to_string(at.line) + ":" + std::to_string(at.column) + ">";
}

}  // namespace

// =============================================================================
// Statements
// =============================================================================

ast::TranslationUnit TreeConverter::convert_unit(TSNode root) const {
    ast::TranslationUnit unit;
    for (const TSNode child : named_children(root)) {
        convert_statement(child, unit.statements);
    }
    return unit;
}

template <typename Node>
ast::Stmt TreeConverter::make_stmt(TSNode node, Node payload) const {
    ast::Stmt stmt;
    stmt.range = range_of(node);
    stmt.uses = FeatureScanner::scan_own(node, source_);
    stmt.node = std::move(payload);
    return stmt;
}

ast::Stmt TreeConverter::unsupported_stmt(TSNode node) const {
    return make_stmt(node, FeatureScanner::scan(node, source_));
}

void TreeConverter::convert_statement(TSNode node, std::vector<ast::Stmt>& out) const {
    const std::string_view kind = kind_of(node);
    std::optional<ast::Stmt> stmt;

    if (kind == "expression_statement") {
        auto inner = first_named_child(node);
        if (!inner) {
            return;  // empty statement `;`
        }
        stmt = make_stmt(node, ast::ExprStmt{convert_expr(*inner)});
    } else if (kind == "compound_statement") {
        stmt = make_stmt(node, convert_block(node));
    } else if (kind == "declaration") {
        convert_declaration(node, out);
        return;
    } else if (kind == "function_definition") {
        stmt = convert_function_definition(node);
    } else if (kind == "if_statement") {
        stmt = convert_if(node);
    } else if (kind == "while_statement") {
        const TSNode condition = field(node, "condition");
        if (!has_field(condition, "initializer")) {  // `while (init; cond)` is not C++
            ast::WhileStmt w;
            w.condition = convert_condition(condition);
            w.body = convert_child_statement(field(node, "body"));
            stmt = make_stmt(node, std::move(w));
        }
    } else if (kind == "do_statement") {
        ast::DoWhileStmt d;
        d.body = convert_child_statement(field(node, "body"));
        d.condition = convert_expr_ptr(field(node, "condition"));
        stmt = make_stmt(node, std::move(d));
    } else if (kind == "for_statement") {
        stmt = convert_for(node);
    } else if (kind == "for_range_loop") {
        stmt = convert_range_for(node);
    } else if (kind == "break_statement") {
        stmt = make_stmt(node, ast::BreakStmt{});
    } else if (kind == "continue_statement") {
        stmt = make_stmt(node, ast::ContinueStmt{});
    } else if (kind == "throw_statement") {
        ast::ThrowStmt t;
        if (auto value = first_named_child(node)) {
            t.value = convert_expr_ptr(*value);
        }
        stmt = make_stmt(node, std::move(t));
    } else if (kind == "try_statement") {
        stmt = convert_try(node);
    } else if (kind == "concept_definition") {
        const TSNode name = field(node, "name");
        const auto children = named_children(node);
        if (!ts_node_is_null(name) && children.size() == 2) {
            ast::ConceptDef c;
            c.name = std::string(text(name));
            c.name_range = range_of(name);
            c.constraint = std::make_unique<ast::Expr>(convert_constraint(children.back()));
            stmt = make_stmt(node, std::move(c));
        }
    } else if (kind == "return_statement") {
        ast::ReturnStmt r;
        if (auto value = first_named_child(node)) {
            r.value = convert_expr_ptr(*value);
        }
        stmt = make_stmt(node, std::move(r));
    } else if (kind == "switch_statement") {
        stmt = convert_switch(node);
    } else if (kind == "struct_specifier" || kind == "class_specifier") {
        if (auto record = convert_record(node)) {
            stmt = make_stmt(node, std::move(*record));
        }
    } else if (kind == "enum_specifier") {
        if (auto e = convert_enum(node)) {
            stmt = make_stmt(node, std::move(*e));
        }
    } else if (kind == "type_definition") {
        stmt = convert_typedef(node);
    } else if (kind == "alias_declaration") {
        stmt = convert_alias(node);
    } else if (kind == "template_declaration") {
        stmt = convert_template(node);
    } else if (kind == "preproc_include") {
        // The standard library is always available: `#include <vector>` is a no-op.
        stmt = make_stmt(node, ast::Block{});
    } else if (kind == "namespace_definition") {
        stmt = convert_namespace(node);
    } else if (kind == "namespace_alias_definition") {
        const TSNode name = field(node, "name");
        const auto parts = named_children(node);
        if (!ts_node_is_null(name) && parts.size() == 2) {
            ast::NamespaceAlias alias;
            alias.name = std::string(text(name));
            alias.name_range = range_of(name);
            alias.target = namespace_path(parts.back());
            stmt = make_stmt(node, std::move(alias));
        }
    } else if (kind == "using_declaration") {
        stmt = convert_using(node);
    } else if (kind == "attributed_statement") {  // `[[fallthrough]];`, `[[likely]] { ... }`
        convert_statement(named_children(node).back(), out);
        return;
    } else if (kind == "static_assert_declaration") {
        ast::StaticAssert sa;
        sa.condition = convert_expr_ptr(field(node, "condition"));
        const TSNode message = field(node, "message");
        if (!ts_node_is_null(message)) {
            auto decoded = convert_expr(message);
            if (auto* str = std::get_if<ast::StringLiteral>(&decoded.node)) {
                sa.message = str->value;
            }
        }
        stmt = make_stmt(node, std::move(sa));
    }

    out.push_back(stmt ? std::move(*stmt) : unsupported_stmt(node));
}

std::optional<ast::Stmt> TreeConverter::convert_namespace(TSNode node) const {
    const TSNode name = field(node, "name");
    const TSNode body = field(node, "body");
    if (ts_node_is_null(body)) {
        return std::nullopt;
    }
    // `namespace farm::animals { ... }` is one inside the other; one without a name is used by the one around.
    std::vector<std::string> path{"(anonymous namespace)"};
    if (!ts_node_is_null(name)) {
        path = namespace_path(name);
    }
    std::vector<ast::Stmt> inside;
    for (const TSNode child : named_children(body)) {
        convert_statement(child, inside);
    }
    for (auto it = path.rbegin(); it != path.rend(); ++it) {
        ast::NamespaceDef ns;
        ns.name = std::move(*it);
        ns.name_range = range_of(ts_node_is_null(name) ? ts_node_child(node, 0) : name);
        ns.is_inline = ts_node_is_null(name) || has_child_kind(node, "inline");
        ns.body = std::move(inside);
        inside.clear();
        inside.push_back(make_stmt(node, std::move(ns)));
    }
    return std::move(inside.front());
}

std::vector<std::string> TreeConverter::namespace_path(TSNode node) const {
    if (kind_of(node) != "nested_namespace_specifier") {
        return {std::string(text(node))};
    }
    std::vector<std::string> path;
    for (const TSNode part : named_children(node)) {
        for (std::string& name : namespace_path(part)) {
            path.push_back(std::move(name));
        }
    }
    return path;
}

std::optional<ast::Stmt> TreeConverter::convert_using(TSNode node) const {
    ast::UsingDecl u;
    u.directive = has_child_kind(node, "namespace");
    u.is_enum = has_child_kind(node, "enum");
    const auto target = first_named_child(node);
    std::shared_ptr<ast::TypeSpec> scope_class;
    const auto last = target ? convert_scope(*target, u.scope, scope_class) : std::nullopt;
    if (!last || scope_class || !is_name_kind(kind_of(*last))) {
        return std::nullopt;
    }
    u.name = std::string(text(*last));
    return make_stmt(node, std::move(u));
}

ast::Stmt TreeConverter::with_initializer(TSNode node, TSNode holder, ast::Stmt stmt) const {
    const TSNode init = field(holder, "initializer");
    if (ts_node_is_null(init) || kind_of(init) != "init_statement") {
        return stmt;
    }
    ast::Block block;
    for (const TSNode child : named_children(init)) {
        convert_statement(child, block.statements);
    }
    block.statements.push_back(std::move(stmt));
    return make_stmt(node, std::move(block));
}

ast::Attributes TreeConverter::convert_attributes(TSNode node) const {
    ast::Attributes out;
    for (const TSNode child : named_children(node)) {
        if (kind_of(child) != "attribute_declaration") {
            continue;
        }
        for (const TSNode attribute : named_children(child)) {
            const TSNode name = field(attribute, "name");
            if (ts_node_is_null(name) || has_field(attribute, "prefix")) {
                continue;  // `[[gnu::packed]]`: of one compiler
            }
            out.nodiscard = out.nodiscard || text(name) == "nodiscard";
            if (text(name) == "deprecated") {
                out.deprecated = true;
                const TSNode args = named_children(attribute).back();
                if (const auto reason = first_named_child(args); reason && kind_of(args) == "argument_list") {
                    const ast::Expr written = convert_expr(*reason);
                    if (const auto* const string = std::get_if<ast::StringLiteral>(&written.node)) {
                        out.reason = string->value;
                    }
                }
            }
        }
    }
    return out;
}

ast::StmtPtr TreeConverter::convert_child_statement(TSNode node) const {
    std::vector<ast::Stmt> stmts;
    if (!ts_node_is_null(node)) {
        convert_statement(node, stmts);
    }
    if (stmts.size() == 1) {
        return std::make_unique<ast::Stmt>(std::move(stmts.front()));
    }
    // `while (x);` has an empty body; a declaration that also defines a
    // struct yields two statements. Either way, wrap them in a block.
    ast::Block block{std::move(stmts)};
    auto wrapper = std::make_unique<ast::Stmt>();
    wrapper->range = ts_node_is_null(node) ? SourceRange{} : range_of(node);
    wrapper->node = std::move(block);
    return wrapper;
}

ast::Block TreeConverter::convert_block(TSNode node) const {
    ast::Block block;
    for (const TSNode child : named_children(node)) {
        convert_statement(child, block.statements);
    }
    return block;
}

ast::Condition TreeConverter::convert_condition(TSNode node) const {
    ast::Condition condition;
    if (ts_node_is_null(node)) {
        return condition;
    }
    condition.range = range_of(node);
    if (kind_of(node) != "condition_clause") {
        condition.expr = convert_expr_ptr(node);
        return condition;
    }
    const TSNode value = field(node, "value");
    if (ts_node_is_null(value)) {
        condition.expr = std::make_unique<ast::Expr>(unsupported_expr(node));
        return condition;
    }
    if (kind_of(value) == "declaration") {
        auto type = convert_type_spec(value);
        ast::Declarator declarator;
        const TSNode name = field(value, "declarator");
        const TSNode init = field(value, "value");
        if (!type || ts_node_is_null(name) || ts_node_is_null(init) || !convert_declarator(name, declarator)) {
            condition.expr = std::make_unique<ast::Expr>(unsupported_expr(value));
            return condition;
        }
        auto decl = std::make_unique<ast::DeclStmt>();
        decl->type = std::move(*type);
        ast::VarDeclarator var;
        var.declarator = std::move(declarator);
        var.range = range_of(value);
        if (kind_of(init) == "initializer_list") {
            var.style = ast::InitStyle::List;
        } else {
            var.style = ast::InitStyle::Copy;
        }
        var.init = convert_expr_ptr(init);
        decl->vars.push_back(std::move(var));
        condition.decl = std::move(decl);
        return condition;
    }
    condition.expr = convert_expr_ptr(value);
    return condition;
}

std::optional<ast::Stmt> TreeConverter::convert_if(TSNode node) const {
    ast::IfStmt s;
    s.is_constexpr = has_child_kind(node, "constexpr");
    s.condition = convert_condition(field(node, "condition"));
    s.then_stmt = convert_child_statement(field(node, "consequence"));
    const TSNode alternative = field(node, "alternative");
    if (!ts_node_is_null(alternative)) {
        const TSNode inner = kind_of(alternative) == "else_clause" ? ts_node_named_child(alternative, 0) : alternative;
        s.else_stmt = convert_child_statement(inner);
    }
    return with_initializer(node, field(node, "condition"), make_stmt(node, std::move(s)));
}

std::optional<ast::Stmt> TreeConverter::convert_for(TSNode node) const {
    ast::ForStmt f;
    const TSNode init = field(node, "initializer");
    if (!ts_node_is_null(init)) {
        std::vector<ast::Stmt> stmts;
        if (kind_of(init) == "declaration") {
            convert_declaration(init, stmts);
        } else {
            stmts.push_back(make_stmt(init, ast::ExprStmt{convert_expr(init)}));
        }
        if (stmts.size() != 1) {
            return std::nullopt;
        }
        f.init = std::make_unique<ast::Stmt>(std::move(stmts.front()));
    }
    const TSNode condition = field(node, "condition");
    if (!ts_node_is_null(condition)) {
        f.condition = convert_expr_ptr(condition);
    }
    const TSNode update = field(node, "update");
    if (!ts_node_is_null(update)) {
        f.update = convert_expr_ptr(update);
    }
    f.body = convert_child_statement(field(node, "body"));
    return make_stmt(node, std::move(f));
}

std::optional<ast::Stmt> TreeConverter::convert_range_for(TSNode node) const {
    ast::RangeForStmt r;
    auto type = convert_type_spec(node);
    const TSNode declarator = field(node, "declarator");
    const TSNode right = field(node, "right");
    if (!type || ts_node_is_null(declarator) || ts_node_is_null(right)) {
        return std::nullopt;
    }
    r.variable.type = std::move(*type);
    ast::VarDeclarator var;
    if (!convert_declarator(declarator, var.declarator)) {
        return std::nullopt;
    }
    var.range = range_of(declarator);
    r.variable.vars.push_back(std::move(var));
    r.range_expr = convert_expr_ptr(right);
    r.body = convert_child_statement(field(node, "body"));
    return with_initializer(node, node, make_stmt(node, std::move(r)));
}

std::optional<ast::Stmt> TreeConverter::convert_switch(TSNode node) const {
    ast::SwitchStmt s;
    s.condition = convert_condition(field(node, "condition"));
    const TSNode body = field(node, "body");
    if (ts_node_is_null(body)) {
        return std::nullopt;
    }
    for (const TSNode child : named_children(body)) {
        if (kind_of(child) == "using_declaration" && s.cases.empty()) {
            convert_statement(child, s.declarations);
            continue;
        }
        if (kind_of(child) != "case_statement") {
            return std::nullopt;  // statements before the first label are unreachable
        }
        ast::SwitchCase c;
        c.range = range_of(child);
        const TSNode value = field(child, "value");
        if (!ts_node_is_null(value)) {
            c.value = convert_expr_ptr(value);
        }
        for (const TSNode stmt : named_children(child)) {
            if (!ts_node_is_null(value) && ts_node_eq(stmt, value)) {
                continue;
            }
            convert_statement(stmt, c.statements);
        }
        s.cases.push_back(std::move(c));
    }
    return with_initializer(node, field(node, "condition"), make_stmt(node, std::move(s)));
}

void TreeConverter::convert_declaration(TSNode node, std::vector<ast::Stmt>& out) const {
    const TSNode type_node = field(node, "type");
    // `struct P { ... } p;` defines the type and declares a variable.
    if (!ts_node_is_null(type_node) && has_field(type_node, "body") && is_type_definition(type_node)) {
        convert_statement(type_node, out);
    }

    auto declarators = children_with_field(node, "declarator");
    // `Barn& Barn::operator=(Barn&&) = default;`: the grammar takes the word for an initial value.
    const bool defaulted = declarators.size() == 1 && kind_of(declarators.front()) == "init_declarator" &&
                           is_function_declarator(field(declarators.front(), "declarator")) &&
                           text(field(declarators.front(), "value")) == "default";
    if (defaulted) {
        declarators.front() = field(declarators.front(), "declarator");
    }
    if (declarators.size() == 1 && is_function_declarator(declarators.front())) {
        if (auto fn = convert_function_decl(node, declarators.front())) {
            if (defaulted) {
                fn->is_defaulted = true;
            } else {
                fn->object_reading = convert_object_reading(node, declarators.front());
            }
            out.push_back(make_stmt(node, ast::FunctionDef{std::move(*fn)}));
            return;
        }
        out.push_back(unsupported_stmt(node));
        return;
    }

    auto type = convert_type_spec(node);
    if (!type) {
        out.push_back(unsupported_stmt(node));
        return;
    }
    ast::DeclStmt decl;
    decl.type = std::move(*type);
    for (const TSNode d : declarators) {
        // `T a(n), b(f(m));`: one of several, it is taken for an object.
        auto var = is_function_declarator(d) ? convert_object_declarator(d) : convert_var_declarator(d);
        if (!var) {
            out.push_back(unsupported_stmt(node));
            return;
        }
        decl.vars.push_back(std::move(*var));
    }
    if (decl.vars.empty()) {
        return;  // `struct P { ... };` written as a declaration
    }
    out.push_back(make_stmt(node, std::move(decl)));
}

std::optional<ast::Stmt> TreeConverter::convert_function_definition(TSNode node) const {
    auto fn = convert_function_decl(node, field(node, "declarator"));
    if (!fn) {
        return std::nullopt;
    }
    // `void show(auto x)` (C++20) is `template <class auto#0> void show(auto#0 x)`.
    ast::TemplateDecl t;
    for (ast::Param& p : fn->params) {
        if (p.type.name != "auto") {
            continue;
        }
        ast::TemplateParam invented;
        invented.name = "auto#" + std::to_string(t.params.size());
        invented.range = p.type.range;
        invented.is_pack = p.is_pack;
        p.expands = {invented.name};
        if (p.type.auto_constraint) {
            invented.constraint = std::move(*p.type.auto_constraint);
        }
        p.type.name = invented.name;
        p.type.auto_constraint.reset();
        t.params.push_back(std::move(invented));
    }
    if (t.params.empty()) {
        return make_stmt(node, ast::FunctionDef{std::move(*fn)});
    }
    t.inner = std::make_unique<ast::Stmt>(make_stmt(node, ast::FunctionDef{std::move(*fn)}));
    return make_stmt(node, std::move(t));
}

std::optional<std::vector<ast::TemplateParam>> TreeConverter::convert_template_params(TSNode node) const {
    const TSNode params = kind_of(node) == "template_parameter_list" ? node : field(node, "parameters");
    if (ts_node_is_null(params)) {
        return std::nullopt;
    }
    std::vector<ast::TemplateParam> out;
    // One without a name cannot be mentioned: `template <class, class = void>`.
    const auto add = [&](TSNode name, TSNode node_of, std::optional<ast::TypeDesc> fallback,
                         std::optional<ast::TypeSpec> constraint) {
        const bool named = !ts_node_is_null(name);
        out.push_back(ast::TemplateParam{named ? std::string(text(name)) : "#" + std::to_string(out.size()),
                                         range_of(named ? name : node_of), std::move(fallback), std::move(constraint)});
        out.back().is_pack = kind_of(node_of).starts_with("variadic");
    };
    for (const TSNode p : named_children(params)) {
        if (kind_of(p) == "optional_type_parameter_declaration") {
            const TSNode name = field(p, "name");
            const TSNode type = field(p, "default_type");
            if (ts_node_is_null(type)) {
                return std::nullopt;
            }
            std::optional<ast::TypeDesc> desc;
            if (kind_of(type) == "type_descriptor") {
                desc = convert_type_desc(type);
            } else if (auto spec = convert_type_node(type)) {
                desc.emplace();
                desc->spec = std::move(*spec);
                complete_default_type(type, *desc);
            }
            if (!desc) {
                return std::nullopt;
            }
            add(name, p, std::move(desc), std::nullopt);
            continue;
        }
        if (kind_of(p) == "parameter_declaration" || kind_of(p) == "optional_parameter_declaration" ||
            kind_of(p) == "variadic_parameter_declaration") {
            // `Number T`: a type constrained by a concept (C++20). Non-type
            // parameters look the same; analysis tells them apart.
            const TSNode type = field(p, "type");
            TSNode name = field(p, "declarator");
            if (!ts_node_is_null(name) && kind_of(name) == "variadic_declarator") {
                name = first_named_child(name).value_or(TSNode{});
            }
            if (ts_node_is_null(type) || (!ts_node_is_null(name) && kind_of(name) != "identifier")) {
                return std::nullopt;
            }
            auto spec = convert_type_node(type);
            if (!spec) {
                return std::nullopt;
            }
            std::optional<ast::TypeDesc> fallback;
            if (const TSNode value = field(p, "default_value"); !ts_node_is_null(value)) {  // `int N = 3`
                fallback.emplace();
                fallback->spec.range = range_of(value);
                fallback->value = std::make_shared<ast::Expr>(convert_expr(value));
            }
            add(name, p, std::move(fallback), std::move(spec));
            continue;
        }
        if (kind_of(p) != "type_parameter_declaration" && kind_of(p) != "variadic_type_parameter_declaration") {
            return std::nullopt;  // template-template parameters
        }
        add(first_named_child(p).value_or(TSNode{}), p, std::nullopt, std::nullopt);
    }
    return out;
}

void TreeConverter::complete_default_type(TSNode type, ast::TypeDesc& desc) const {
    const TSNode before = ts_node_prev_sibling(type);
    desc.spec.is_const = desc.spec.is_const || has_const_between(before, type);
    const SourceRange range = range_of(type);
    for (std::size_t at = ts_node_end_byte(type); at < source_.size(); ++at) {
        const char c = source_[at];
        if (c == '*') {
            desc.declarator.parts.push_back({ast::DeclaratorKind::Pointer, nullptr, false, {}, range});
        } else if (c == '&') {
            const bool twice = at + 1 < source_.size() && source_[at + 1] == '&';
            desc.declarator.parts.push_back(
                {twice ? ast::DeclaratorKind::RvalueReference : ast::DeclaratorKind::Reference,
                 nullptr,
                 false,
                 {},
                 range});
            at += twice ? 1 : 0;
        } else if (source_.substr(at).starts_with("const")) {  // `T const`, `T* const`
            (desc.declarator.parts.empty() ? desc.spec.is_const : desc.declarator.parts.back().is_const) = true;
            at += std::string_view("const").size() - 1;
        } else if (c != ' ' && c != '\t' && c != '\n' && c != '\r') {
            break;
        }
    }
}

bool TreeConverter::has_const_between(TSNode first, TSNode second) const {
    if (ts_node_is_null(first) || ts_node_is_null(second)) {
        return false;
    }
    const std::size_t from = ts_node_end_byte(first);
    const std::size_t to = ts_node_start_byte(second);
    return from < to && source_.substr(from, to - from).find("const") != std::string_view::npos;
}

std::optional<ast::Param> TreeConverter::convert_param(TSNode p) const {
    const std::string_view kind = kind_of(p);
    if (kind != "parameter_declaration" && kind != "optional_parameter_declaration" &&
        kind != "variadic_parameter_declaration") {
        return std::nullopt;
    }
    ast::Param param;
    param.range = range_of(p);
    param.is_pack = kind == "variadic_parameter_declaration";
    auto type = convert_type_spec(p);
    if (!type) {
        return std::nullopt;
    }
    param.type = std::move(*type);
    const TSNode d = field(p, "declarator");
    if (!ts_node_is_null(d) && !convert_declarator(d, param.declarator)) {
        return std::nullopt;
    }
    if (param.is_pack) {
        param.expands = names_in(field(p, "type"));
    }
    const TSNode def = field(p, "default_value");
    if (!ts_node_is_null(def)) {
        param.default_value = convert_expr_ptr(def);
    }
    return param;
}

std::optional<ast::Stmt> TreeConverter::convert_try(TSNode node) const {
    ast::TryStmt t;
    const TSNode body = field(node, "body");
    if (ts_node_is_null(body)) {
        return std::nullopt;
    }
    t.body = std::make_unique<ast::Stmt>(make_stmt(body, convert_block(body)));
    for (const TSNode child : named_children(node)) {
        if (kind_of(child) != "catch_clause") {
            continue;
        }
        ast::CatchClause c;
        c.range = range_of(child);
        const TSNode params = field(child, "parameters");
        const TSNode handler = field(child, "body");
        if (ts_node_is_null(params) || ts_node_is_null(handler)) {
            return std::nullopt;
        }
        const auto declared = named_children(params);
        if (declared.size() == 1) {
            c.param = convert_param(declared.front());
            if (!c.param) {
                return std::nullopt;
            }
        } else if (!declared.empty() || text(params).find("...") == std::string_view::npos) {
            return std::nullopt;
        }
        c.body = std::make_unique<ast::Stmt>(make_stmt(handler, convert_block(handler)));
        t.catches.push_back(std::move(c));
    }
    if (t.catches.empty()) {
        return std::nullopt;
    }
    return make_stmt(node, std::move(t));
}

std::optional<ast::MethodTemplate> TreeConverter::convert_method_template(TSNode node) const {
    auto params = convert_template_params(node);
    const auto children = named_children(node);
    if (!params || children.empty()) {
        return std::nullopt;
    }
    const TSNode inner = children.back();
    const std::string_view kind = kind_of(inner);
    auto declarator = TSNode{};
    if (kind == "function_definition") {
        declarator = field(inner, "declarator");
    } else if (kind == "field_declaration" || kind == "declaration") {
        const auto declarators = children_with_field(inner, "declarator");
        if (declarators.size() != 1 || !is_function_declarator(declarators.front())) {
            return std::nullopt;
        }
        declarator = declarators.front();
    } else {
        return std::nullopt;
    }
    auto fn = convert_function_decl(inner, declarator);
    if (!fn || fn->is_destructor || fn->is_virtual) {
        return std::nullopt;
    }
    ast::MethodTemplate t;
    t.params = std::move(*params);
    for (const TSNode child : children) {
        if (kind_of(child) == "requires_clause") {
            t.requires_clause = std::make_unique<ast::Expr>(convert_clause(child));
        }
    }
    t.decl = std::move(*fn);
    return t;
}

std::optional<ast::TemplateDecl> TreeConverter::convert_template_head(TSNode node) const {
    ast::TemplateDecl t;
    auto params = convert_template_params(node);
    if (!params) {
        return std::nullopt;
    }
    t.params = std::move(*params);
    for (const TSNode child : named_children(node)) {
        if (kind_of(child) == "requires_clause") {
            t.requires_clause = std::make_unique<ast::Expr>(convert_clause(child));
        }
    }
    return t;
}

std::optional<ast::Stmt> TreeConverter::convert_template(TSNode node) const {
    auto t = convert_template_head(node);
    const auto children = named_children(node);
    if (!t || children.empty()) {
        return std::nullopt;
    }
    std::vector<ast::Stmt> inner;
    convert_statement(children.back(), inner);
    if (inner.size() != 1) {
        return std::nullopt;
    }
    if (std::holds_alternative<ast::FunctionDef>(inner.front().node) && !t->params.empty()) {
        t->signature = signature_of(node, children.back(), t->params);
    }
    t->inner = std::make_unique<ast::Stmt>(std::move(inner.front()));
    return make_stmt(node, std::move(*t));
}

std::string TreeConverter::signature_of(TSNode node, TSNode function,
                                        const std::vector<ast::TemplateParam>& params) const {
    std::string out;
    // `named`: inside the declarator of a parameter, whose name does not count.
    const auto write = [&](const auto& self, TSNode n, bool named) -> void {
        const std::string_view kind = kind_of(n);
        if (kind == "comment" || kind == "noexcept" || (named && kind == "identifier")) {
            return;
        }
        if (kind == "type_parameter_declaration" || kind == "optional_type_parameter_declaration" ||
            kind == "variadic_type_parameter_declaration") {
            out += kind.starts_with("variadic") ? "typename... " : "typename ";
            return;
        }
        const std::uint32_t count = ts_node_child_count(n);
        if (count == 0) {
            const std::string_view written = text(n);
            const auto param = std::ranges::find(params, written, &ast::TemplateParam::name);
            out += param == params.end() ? std::string(written) : "#" + std::to_string(param - params.begin());
            out += ' ';
            return;
        }
        for (std::uint32_t i = 0; i < count; ++i) {
            const TSNode child = ts_node_child(n, i);
            const char* const name = ts_node_field_name_for_child(n, i);
            const std::string_view role = name == nullptr ? std::string_view{} : name;
            if (role == "default_value" || (kind == "optional_parameter_declaration" && kind_of(child) == "=")) {
                continue;
            }
            // A reference has its name as a child without a role.
            const bool declarator = role == "declarator" || (named && kind == "reference_declarator");
            self(self, child, declarator);
        }
    };
    write(write, field(node, "parameters"), false);
    for (const TSNode child : named_children(node)) {
        if (kind_of(child) == "requires_clause") {
            write(write, child, false);
        }
    }
    for (const TSNode child : named_children(function)) {  // `const T`, and not `inline` or the body
        if (kind_of(child) == "type_qualifier" && text(child) == "const") {
            out += "const ";
        }
    }
    if (has_field(function, "type")) {
        write(write, field(function, "type"), false);
    }
    write(write, field(function, "declarator"), true);
    return out;
}

std::optional<ast::FriendDecl> TreeConverter::convert_friend(TSNode node) const {
    ast::FriendDecl f;
    f.range = range_of(node);
    std::optional<ast::TemplateDecl> around;
    TSNode inside = node;
    if (kind_of(node) == "template_declaration") {
        around = convert_template_head(node);
        if (!around) {
            return std::nullopt;
        }
        inside = named_children(node).back();
    }
    const auto children = named_children(inside);
    if (children.empty()) {
        return std::nullopt;
    }
    const TSNode what = children.back();
    std::vector<ast::Stmt> declared;
    if (kind_of(what) == "declaration" || kind_of(what) == "function_definition") {
        convert_statement(what, declared);
        if (declared.size() != 1 || std::holds_alternative<ast::Unsupported>(declared.front().node)) {
            return std::nullopt;
        }
        if (around) {
            around->signature = signature_of(node, what, around->params);
        }
    } else {
        auto type = convert_type_node(what);
        if (!type) {
            return std::nullopt;
        }
        f.declares_class = has_child_kind(inside, "class") || has_child_kind(inside, "struct");
        if (!around) {
            f.type = std::move(type);
            return f;
        }
        ast::RecordDef record;  // `template <class T> friend class Box;`
        record.name = type->name;
        record.name_range = type->range;
        record.has_body = false;
        declared.push_back(make_stmt(what, std::move(record)));
    }
    if (around) {
        around->inner = std::make_unique<ast::Stmt>(std::move(declared.front()));
        declared.front() = make_stmt(node, std::move(*around));
    }
    f.declaration = std::make_unique<ast::Stmt>(std::move(declared.front()));
    return f;
}

std::optional<ast::Stmt> TreeConverter::convert_alias(TSNode node) const {
    const TSNode name = field(node, "name");
    const TSNode type = field(node, "type");
    if (ts_node_is_null(name) || ts_node_is_null(type)) {
        return std::nullopt;
    }
    auto desc = convert_type_desc(type);
    if (!desc) {
        return std::nullopt;
    }
    return make_stmt(node, ast::AliasDecl{std::string(text(name)), std::move(*desc)});
}

std::optional<ast::Stmt> TreeConverter::convert_typedef(TSNode node) const {
    const auto declarators = children_with_field(node, "declarator");
    auto spec = convert_type_spec(node);
    if (declarators.size() != 1 || !spec) {
        return std::nullopt;
    }
    ast::TypeDesc desc;
    desc.spec = std::move(*spec);
    if (!convert_declarator(declarators.front(), desc.declarator)) {
        return std::nullopt;
    }
    std::string name = std::move(desc.declarator.name);
    desc.declarator.name.clear();
    return make_stmt(node, ast::AliasDecl{std::move(name), std::move(desc)});
}

// =============================================================================
// Declarations
// =============================================================================

std::optional<ast::TypeSpec> TreeConverter::convert_type_spec(TSNode decl, bool is_field) const {
    ast::TypeSpec spec;
    const TSNode type = field(decl, "type");
    if (!ts_node_is_null(type)) {
        auto converted = convert_type_node(type);
        if (!converted) {
            return std::nullopt;
        }
        spec = std::move(*converted);
    }
    const std::uint32_t count = ts_node_child_count(decl);
    for (std::uint32_t i = 0; i < count; ++i) {
        const TSNode child = ts_node_child(decl, i);
        const std::string_view kind = kind_of(child);
        if (kind == "type_qualifier") {
            const auto q = text(child);
            if (q == "const") {
                spec.is_const = true;
            } else if (q == "constexpr") {
                spec.is_constexpr = true;
                spec.is_const = true;
            } else if (q == "consteval") {
                spec.is_constexpr = true;
                spec.is_consteval = true;
            } else if (q == "constinit") {
                spec.is_constinit = true;
            } else if (q == "inline") {
                spec.is_inline = true;
            } else if (q == "mutable" && is_field) {
                spec.is_mutable = true;
            } else if (q != "volatile") {
                return std::nullopt;
            }
        } else if (kind == "storage_class_specifier") {
            const auto s = text(child);
            if (s == "static") {
                spec.is_static = true;
            } else if (s == "inline") {
                spec.is_inline = true;
            } else {
                return std::nullopt;  // extern, register, thread_local...
            }
        }
    }
    return spec;
}

std::optional<ast::TypeSpec> TreeConverter::convert_type_node(TSNode type) const {
    ast::TypeSpec spec;
    spec.range = range_of(type);
    const std::string_view kind = kind_of(type);
    if (kind == "primitive_type" || kind == "type_identifier" || kind == "identifier") {
        spec.name = std::string(text(type));
        return spec;
    }
    if (kind == "sized_type_specifier") {
        spec.name = collapse_spaces(text(type));
        return spec;
    }
    if (kind == "placeholder_type_specifier") {
        const TSNode constraint = field(type, "constraint");
        if (!ts_node_is_null(constraint)) {
            auto concept_spec = convert_type_node(constraint);  // `std::integral auto`
            if (!concept_spec) {
                return std::nullopt;
            }
            spec.auto_constraint = std::make_shared<ast::TypeSpec>(std::move(*concept_spec));
        } else if (text(type) != "auto") {
            spec.decltype_auto = true;
        }
        spec.name = "auto";
        return spec;
    }
    if (kind == "decltype") {
        const auto expr = first_named_child(type);
        if (!expr) {
            return std::nullopt;
        }
        spec.name = collapse_spaces(text(type));
        spec.decltype_of = std::make_shared<ast::Expr>(convert_expr(*expr));
        return spec;
    }
    if (is_type_definition(type)) {
        const TSNode name = field(type, "name");
        if (ts_node_is_null(name)) {
            spec.name = unnamed(type);  // `struct { int x; } point;`
            return spec;
        }
        return convert_type_node(name);
    }
    if (kind == "dependent_type") {  // `typename T::value_type`
        const auto named = first_named_child(type);
        return named ? convert_type_node(*named) : std::nullopt;
    }
    if (kind == "template_type" || kind == "template_function") {
        const TSNode name = field(type, "name");
        auto args = convert_template_args(field(type, "arguments"));
        if (ts_node_is_null(name) || !args) {
            return std::nullopt;
        }
        spec.name = std::string(text(name));
        spec.empty_args = args->empty();
        spec.template_args = std::move(*args);
        return spec;
    }
    if (kind == "qualified_identifier") {
        const auto last = convert_scope(type, spec.scope, spec.scope_class);
        auto inner = last ? convert_type_node(*last) : std::nullopt;
        if (!inner) {
            return std::nullopt;
        }
        inner->scope = std::move(spec.scope);
        inner->scope_class = std::move(spec.scope_class);
        inner->range = spec.range;
        return inner;
    }
    return std::nullopt;
}

std::optional<TSNode> TreeConverter::convert_scope(TSNode node, std::vector<std::string>& scope,
                                                   std::shared_ptr<ast::TypeSpec>& scope_class) const {
    TSNode current = node;
    while (kind_of(current) == "qualified_identifier") {
        const TSNode outer = field(current, "scope");
        if (ts_node_is_null(outer)) {
            scope.emplace_back();  // `::name`: the global namespace
        } else if (is_name_kind(kind_of(outer))) {
            scope.emplace_back(text(outer));
        } else if (kind_of(outer) == "template_type" || kind_of(outer) == "decltype") {
            auto type = convert_type_node(outer);
            if (!type) {
                return std::nullopt;
            }
            type->scope = std::move(scope);
            type->scope_class = std::move(scope_class);
            scope_class = std::make_shared<ast::TypeSpec>(std::move(*type));
            scope = {collapse_spaces(text(outer))};
        } else {
            return std::nullopt;
        }
        current = field(current, "name");
        if (!ts_node_is_null(current) && kind_of(current) == "dependent_name") {  // `T::template make<int>()`
            current = first_named_child(current).value_or(TSNode{});
        }
        if (ts_node_is_null(current)) {
            return std::nullopt;
        }
    }
    return current;
}

bool TreeConverter::convert_declarator(TSNode node, ast::Declarator& out) const {
    TSNode current = node;
    while (!ts_node_is_null(current)) {
        const std::string_view kind = kind_of(current);
        if (is_name_kind(kind)) {
            out.name = std::string(text(current));
            out.range = range_of(current);
            return true;
        }
        if (kind == "template_function") {  // `template <> constexpr bool is_cow<Cow> = true;`
            out.arguments = convert_template_args(field(current, "arguments"));
            out.range = range_of(current);
            current = field(current, "name");
            out.name = ts_node_is_null(current) ? std::string() : std::string(text(current));
            return out.arguments && !out.name.empty();
        }
        if (kind == "variadic_declarator") {  // `Ts... args`
            const auto name = first_named_child(current);
            current = name ? *name : TSNode{};
            continue;
        }
        if (kind == "qualified_identifier") {
            const auto last = convert_scope(current, out.scope, out.scope_class);
            if (!last || !is_name_kind(kind_of(*last))) {
                return false;
            }
            out.name = std::string(text(*last));
            out.range = range_of(current);
            return true;
        }
        if (kind == "pointer_declarator" || kind == "abstract_pointer_declarator") {
            ast::DeclaratorPart part;
            part.kind = ast::DeclaratorKind::Pointer;
            part.range = range_of(current);
            const std::uint32_t count = ts_node_named_child_count(current);
            for (std::uint32_t i = 0; i < count; ++i) {
                const TSNode child = ts_node_named_child(current, i);
                if (kind_of(child) == "type_qualifier" && text(child) == "const") {
                    part.is_const = true;
                }
            }
            out.parts.push_back(std::move(part));
            current = field(current, "declarator");
            continue;
        }
        if (kind == "reference_declarator" || kind == "abstract_reference_declarator") {
            ast::DeclaratorPart part;
            part.kind =
                has_child_kind(current, "&&") ? ast::DeclaratorKind::RvalueReference : ast::DeclaratorKind::Reference;
            part.range = range_of(current);
            out.parts.push_back(std::move(part));
            auto inner = first_named_child(current);
            current = inner ? *inner : TSNode{};
            if (!inner) {
                return true;
            }
            continue;
        }
        if (kind == "array_declarator" || kind == "abstract_array_declarator") {
            ast::DeclaratorPart part;
            part.kind = ast::DeclaratorKind::Array;
            part.range = range_of(current);
            const TSNode size = field(current, "size");
            if (!ts_node_is_null(size)) {
                part.size = convert_expr_ptr(size);
            }
            out.parts.push_back(std::move(part));
            current = field(current, "declarator");
            continue;
        }
        if (kind == "structured_binding_declarator") {
            for (const TSNode child : named_children(current)) {
                if (kind_of(child) != "identifier") {
                    return false;
                }
                out.bindings.emplace_back(text(child));
            }
            out.range = range_of(current);
            return !out.bindings.empty();
        }
        if (kind == "function_declarator" || kind == "abstract_function_declarator") {
            // `(*f)(int)` or `(*)(int)`: a function type, only under a pointer
            // (`int f(int)` declares a function and is not converted here).
            const TSNode inner = field(current, "declarator");
            const std::string_view inner_kind = ts_node_is_null(inner) ? "" : kind_of(inner);
            // `int(int)` alone, a function type, only as an abstract declarator
            // (`std::function<int(int)>`).
            const bool function_type = kind == "abstract_function_declarator" && ts_node_is_null(inner);
            if (!function_type && inner_kind != "parenthesized_declarator" &&
                inner_kind != "abstract_parenthesized_declarator") {
                return false;
            }
            ast::DeclaratorPart part;
            part.kind = ast::DeclaratorKind::Function;
            part.range = range_of(current);
            for (const TSNode p : named_children(field(current, "parameters"))) {
                auto param = convert_param(p);
                if (!param) {
                    return false;
                }
                if (param->type.name == "void" && param->declarator.parts.empty() && param->declarator.name.empty()) {
                    continue;  // `(void)`: no parameters
                }
                part.params.push_back(ast::TypeDesc{std::move(param->type), std::move(param->declarator), nullptr,
                                                    nullptr, std::move(param->expands)});
            }
            out.parts.push_back(std::move(part));
            if (function_type) {
                return true;
            }
            current = inner;
            continue;
        }
        if (kind == "parenthesized_declarator" || kind == "abstract_parenthesized_declarator") {
            auto inner = first_named_child(current);
            if (!inner) {
                return false;
            }
            current = *inner;
            continue;
        }
        return false;
    }
    return true;  // abstract declarator: no name
}

std::optional<ast::VarDeclarator> TreeConverter::convert_var_declarator(TSNode node) const {
    ast::VarDeclarator var;
    var.range = range_of(node);
    if (kind_of(node) != "init_declarator") {
        if (!convert_declarator(node, var.declarator)) {
            return std::nullopt;
        }
        return var;
    }
    if (!convert_declarator(field(node, "declarator"), var.declarator)) {
        return std::nullopt;
    }
    const TSNode value = field(node, "value");
    if (ts_node_is_null(value)) {
        return var;
    }
    const std::string_view kind = kind_of(value);
    if (kind == "argument_list") {
        var.style = ast::InitStyle::Direct;
        auto args = convert_arguments(value);
        if (!args) {
            return std::nullopt;
        }
        var.args = std::move(*args);
    } else if (kind == "initializer_list" && !has_child_kind(node, "=")) {
        var.style = ast::InitStyle::List;
        var.init = convert_expr_ptr(value);
    } else {
        var.style = ast::InitStyle::Copy;
        var.init = convert_expr_ptr(value);
    }
    return var;
}

bool TreeConverter::is_function_declarator(TSNode node) const {
    TSNode current = node;
    while (!ts_node_is_null(current)) {
        const std::string_view kind = kind_of(current);
        if (kind == "operator_cast") {
            return true;
        }
        if (kind == "function_declarator") {
            // `int (*f)(int)` is a pointer; `int (*give(int k))(int)`, a function that returns one.
            const TSNode inner = field(current, "declarator");
            const auto group = !ts_node_is_null(inner) && kind_of(inner) == "parenthesized_declarator"
                                   ? first_named_child(inner)
                                   : std::nullopt;
            if (!group || (kind_of(*group) != "pointer_declarator" && kind_of(*group) != "reference_declarator")) {
                return true;
            }
            current = *group;
            continue;
        }
        if (kind == "pointer_declarator" || kind == "reference_declarator" || kind == "parenthesized_declarator") {
            auto inner = kind == "pointer_declarator" ? std::optional<TSNode>(field(current, "declarator"))
                                                      : first_named_child(current);
            if (!inner || ts_node_is_null(*inner)) {
                return false;
            }
            current = *inner;
            continue;
        }
        return false;
    }
    return false;
}

std::optional<ast::VarDeclarator> TreeConverter::convert_object_declarator(TSNode declarator) const {
    // Only `name(args)`: the most vexing parse. Anything else (`*f(...)`,
    // `f(...) const`, a qualified name) can only be a function.
    if (kind_of(declarator) != "function_declarator" || ts_node_named_child_count(declarator) != 2) {
        return std::nullopt;
    }
    const TSNode name = field(declarator, "declarator");
    const TSNode params = field(declarator, "parameters");
    if (ts_node_is_null(name) || kind_of(name) != "identifier" || ts_node_is_null(params)) {
        return std::nullopt;
    }
    auto args = params_as_args(params);
    if (!args || args->empty()) {
        return std::nullopt;  // `T x();` declares a function in C++ too
    }
    ast::VarDeclarator var;
    var.range = range_of(declarator);
    var.declarator.name = std::string(text(name));
    var.declarator.range = range_of(name);
    var.style = ast::InitStyle::Direct;
    var.args = std::move(*args);
    return var;
}

std::shared_ptr<ast::DeclStmt> TreeConverter::convert_object_reading(TSNode node, TSNode declarator) const {
    auto var = convert_object_declarator(declarator);
    if (!var) {
        return nullptr;
    }
    auto type = convert_type_spec(node);
    if (!type) {
        return nullptr;
    }
    auto decl = std::make_shared<ast::DeclStmt>();
    decl->type = std::move(*type);
    decl->vars.push_back(std::move(*var));
    return decl;
}

std::optional<std::vector<ast::Expr>> TreeConverter::params_as_args(TSNode params) const {
    std::vector<ast::Expr> args;
    for (const TSNode p : named_children(params)) {
        auto arg = param_as_expr(p);
        if (!arg) {
            return std::nullopt;
        }
        args.push_back(std::move(*arg));
    }
    return args;
}

std::optional<ast::Expr> TreeConverter::type_as_call(TSNode type, SourceRange range,
                                                     std::vector<ast::Expr> args) const {
    const std::string_view kind = kind_of(type);
    if (kind == "primitive_type" || kind == "sized_type_specifier") {
        auto spec = convert_type_node(type);
        if (!spec || args.size() != 1) {
            return std::nullopt;
        }
        ast::CastExpr cast;
        cast.kind = ast::CastKind::Functional;
        cast.type.spec = std::move(*spec);
        cast.operand = std::make_unique<ast::Expr>(std::move(args.front()));
        return ast::Expr{range, std::move(cast)};
    }
    ast::CallExpr call;
    call.callee_range = range_of(type);
    call.args = std::move(args);
    TSNode name = type;
    while (kind_of(name) == "qualified_identifier") {
        const TSNode scope = field(name, "scope");
        if (ts_node_is_null(scope) || !is_name_kind(kind_of(scope))) {
            return std::nullopt;
        }
        call.scope.emplace_back(text(scope));
        name = field(name, "name");
        if (ts_node_is_null(name)) {
            return std::nullopt;
        }
    }
    if (kind_of(name) == "template_type") {
        auto targs = convert_template_args(field(name, "arguments"));
        name = field(name, "name");
        if (!targs || ts_node_is_null(name)) {
            return std::nullopt;
        }
        call.empty_args = targs->empty();
        call.template_args = std::move(*targs);
    }
    if (kind_of(name) != "type_identifier") {
        return std::nullopt;
    }
    call.callee = std::string(text(name));
    return ast::Expr{range, std::move(call)};
}

std::optional<ast::Expr> TreeConverter::param_as_expr(TSNode param) const {
    // `kWidth * kHeight`, `a & b`, `a && b`, `grid[2]`, `twice(a)`, `North`,
    // `false`, `args...`: a parameter declaration that is also an expression.
    if (kind_of(param) == "variadic_parameter_declaration") {
        const TSNode name = field(param, "type");
        const TSNode dots = field(param, "declarator");
        if (ts_node_is_null(name) || kind_of(name) != "type_identifier" || ts_node_is_null(dots) ||
            kind_of(dots) != "variadic_declarator" || ts_node_named_child_count(dots) != 0) {
            return std::nullopt;
        }
        std::string pack(text(name));
        auto pattern = std::make_shared<ast::Expr>(ast::Expr{range_of(name), ast::Identifier{pack}});
        return ast::Expr{range_of(param), ast::PackExpansion{std::move(pattern), {std::move(pack)}}};
    }
    if (kind_of(param) != "parameter_declaration" || ts_node_named_child_count(param) > 2) {
        return std::nullopt;
    }
    const TSNode type = field(param, "type");
    if (ts_node_is_null(type)) {
        return std::nullopt;
    }
    const TSNode d = field(param, "declarator");
    const bool abstract = !ts_node_is_null(d) &&
                          (kind_of(d) == "abstract_function_declarator" || kind_of(d) == "abstract_array_declarator");
    if (abstract) {
        return abstract_as_expr(type, d);
    }
    auto lhs = type_as_name(type);
    if (!lhs || ts_node_is_null(d)) {
        return lhs;
    }
    const std::string_view kind = kind_of(d);
    ast::BinaryExpr bin;
    TSNode operand;
    if (kind == "pointer_declarator" && ts_node_named_child_count(d) == 1) {
        bin.op = ast::BinaryOp::Mul;
        operand = field(d, "declarator");
    } else if (kind == "reference_declarator" && ts_node_named_child_count(d) == 1) {
        bin.op = has_child_kind(d, "&&") ? ast::BinaryOp::LogicalAnd : ast::BinaryOp::BitAnd;
        operand = ts_node_named_child(d, 0);
    } else {
        return std::nullopt;  // `Point p`: only a declaration
    }
    auto rhs = declarator_as_expr(operand);
    if (!rhs) {
        return std::nullopt;
    }
    bin.lhs = std::make_unique<ast::Expr>(std::move(*lhs));
    bin.rhs = std::make_unique<ast::Expr>(std::move(*rhs));
    return ast::Expr{range_of(param), std::move(bin)};
}

std::optional<ast::Expr> TreeConverter::type_as_name(TSNode type) const {
    if (kind_of(type) == "type_identifier") {
        const std::string_view spelled = text(type);
        if (spelled == "true" || spelled == "false") {
            return ast::Expr{range_of(type), ast::BoolLiteral{spelled == "true"}};
        }
        if (spelled == "nullptr") {
            return ast::Expr{range_of(type), ast::NullptrLiteral{}};
        }
        return convert_name(type);
    }
    if (kind_of(type) == "qualified_identifier") {
        return convert_name(type);
    }
    return std::nullopt;
}

std::optional<ast::Expr> TreeConverter::abstract_as_expr(TSNode type, TSNode declarator) const {
    // The outermost declarator is the last call or subscript: `grid[2][3]`, `row(1)[2]`.
    const SourceRange range{range_of(type).begin, range_of(declarator).end};
    const TSNode inner = field(declarator, "declarator");
    const bool call = kind_of(declarator) == "abstract_function_declarator";
    if (!call && (kind_of(declarator) != "abstract_array_declarator" || !has_field(declarator, "size"))) {
        return std::nullopt;
    }
    std::optional<std::vector<ast::Expr>> args;
    if (call) {
        args = params_as_args(field(declarator, "parameters"));
        if (!args) {
            return std::nullopt;
        }
        if (ts_node_is_null(inner)) {
            return type_as_call(type, range, std::move(*args));
        }
    }
    auto base = ts_node_is_null(inner) ? type_as_name(type) : abstract_as_expr(type, inner);
    if (!base) {
        return std::nullopt;
    }
    if (call) {
        ast::CallExpr again;
        again.callee_range = base->range;
        again.callee_expr = std::make_unique<ast::Expr>(std::move(*base));
        again.args = std::move(*args);
        return ast::Expr{range, std::move(again)};
    }
    ast::SubscriptExpr sub;
    sub.base = std::make_unique<ast::Expr>(std::move(*base));
    sub.index = convert_expr_ptr(field(declarator, "size"));
    return ast::Expr{range, std::move(sub)};
}

std::optional<ast::Expr> TreeConverter::declarator_as_expr(TSNode declarator) const {
    if (ts_node_is_null(declarator)) {
        return std::nullopt;
    }
    const std::string_view kind = kind_of(declarator);
    if (kind == "identifier") {
        return convert_name(declarator);
    }
    if (kind == "array_declarator" && has_field(declarator, "size")) {
        auto base = declarator_as_expr(field(declarator, "declarator"));
        if (!base) {
            return std::nullopt;
        }
        ast::SubscriptExpr sub;
        sub.base = std::make_unique<ast::Expr>(std::move(*base));
        sub.index = convert_expr_ptr(field(declarator, "size"));
        return ast::Expr{range_of(declarator), std::move(sub)};
    }
    if (kind == "function_declarator" && ts_node_named_child_count(declarator) == 2) {
        const TSNode name = field(declarator, "declarator");
        auto args = params_as_args(field(declarator, "parameters"));
        if (ts_node_is_null(name) || kind_of(name) != "identifier" || !args) {
            return std::nullopt;
        }
        ast::CallExpr call;
        call.callee = std::string(text(name));
        call.callee_range = range_of(name);
        call.args = std::move(*args);
        return ast::Expr{range_of(declarator), std::move(call)};
    }
    return std::nullopt;
}

bool TreeConverter::name_function(TSNode name, ast::FunctionDecl& fn) const {
    if (ts_node_is_null(name)) {
        return false;
    }
    const std::string_view kind = kind_of(name);
    if (kind == "operator_name") {
        // `operator +` -> "operator+"
        std::string spelled;
        for (const char c : text(name)) {
            if (c != ' ' && c != '\t' && c != '\n') {
                spelled.push_back(c);
            }
        }
        fn.declarator.name = spelled;
        return true;
    }
    if (kind == "destructor_name") {
        auto id = first_named_child(name);
        if (!id) {
            return false;
        }
        fn.declarator.name = "~" + std::string(text(*id));
        fn.is_destructor = true;
        return true;
    }
    if (is_name_kind(kind)) {
        fn.declarator.name = std::string(text(name));
        return true;
    }
    if (kind == "template_function") {  // `template <> bool same<double>(double a, double b)`
        fn.declarator.arguments = convert_template_args(field(name, "arguments"));
        return fn.declarator.arguments && name_function(field(name, "name"), fn);
    }
    return false;
}

std::optional<ast::FunctionDecl> TreeConverter::convert_function_decl(TSNode node, TSNode declarator) const {
    ast::FunctionDecl fn;
    fn.range = range_of(node);
    auto ret = convert_type_spec(node);
    if (!ret) {
        return std::nullopt;
    }
    fn.return_type = std::move(*ret);
    if (fn.return_type.is_constexpr) {  // the function is, and not what it returns: `constexpr int& front()`
        fn.return_type.is_const = std::ranges::any_of(named_children(node), [&](TSNode child) {
            return kind_of(child) == "type_qualifier" && text(child) == "const";
        });
    }
    fn.is_static = fn.return_type.is_static;
    fn.is_virtual = has_child_kind(node, "virtual");

    // Return-type modifiers (`int* f()`), then the function declarator.
    TSNode current = declarator;
    while (!ts_node_is_null(current) && kind_of(current) != "function_declarator") {
        const std::string_view kind = kind_of(current);
        ast::DeclaratorPart part;
        part.range = range_of(current);
        if (kind == "pointer_declarator") {
            part.kind = ast::DeclaratorKind::Pointer;
            current = field(current, "declarator");
        } else if (kind == "reference_declarator") {
            part.kind =
                has_child_kind(current, "&&") ? ast::DeclaratorKind::RvalueReference : ast::DeclaratorKind::Reference;
            auto inner = first_named_child(current);
            current = inner ? *inner : TSNode{};
        } else if (kind == "operator_cast") {
            break;
        } else {
            return std::nullopt;
        }
        fn.declarator.parts.push_back(std::move(part));
    }
    if (ts_node_is_null(current)) {
        return std::nullopt;
    }
    fn.is_explicit = has_child_kind(node, "explicit_function_specifier");
    if (kind_of(current) == "operator_cast") {
        // `operator bool() const`: the name is the target type, which is also the result.
        auto target = convert_type_node(field(current, "type"));
        if (!target) {
            return std::nullopt;
        }
        target->is_const = has_child_kind(current, "type_qualifier");
        fn.return_type = std::move(*target);
        fn.is_conversion = true;
        fn.declarator.name = "operator " + fn.return_type.name;
        TSNode inner = field(current, "declarator");
        while (!ts_node_is_null(inner) && kind_of(inner) != "abstract_function_declarator") {
            ast::DeclaratorPart part;  // `operator T&()`, `operator T*()`
            part.range = range_of(inner);
            if (kind_of(inner) == "abstract_pointer_declarator") {
                part.kind = ast::DeclaratorKind::Pointer;
                fn.declarator.name += '*';
                inner = field(inner, "declarator");
            } else if (kind_of(inner) == "abstract_reference_declarator" && !has_child_kind(inner, "&&")) {
                part.kind = ast::DeclaratorKind::Reference;
                fn.declarator.name += '&';
                const auto referenced = first_named_child(inner);
                inner = referenced ? *referenced : TSNode{};
            } else {
                return std::nullopt;
            }
            fn.declarator.parts.push_back(std::move(part));
        }
        if (ts_node_is_null(inner)) {
            return std::nullopt;
        }
        fn.declarator.range = range_of(current);
        current = inner;  // parameters and qualifiers live here
    }

    TSNode name = fn.is_conversion ? TSNode{} : field(current, "declarator");
    if (!fn.is_conversion) {
        if (!ts_node_is_null(name)) {
            const auto last = convert_scope(name, fn.scope, fn.scope_class);
            if (!last) {
                return std::nullopt;
            }
            name = *last;
        }
        // Conversion functions were named above, from their target type.
        if (!name_function(name, fn)) {
            return std::nullopt;
        }
        fn.declarator.range = range_of(name);
        fn.is_constructor = !fn.is_destructor && fn.return_type.name.empty() && kind_of(name) != "operator_name";
    }

    const TSNode params = field(current, "parameters");
    if (ts_node_is_null(params)) {
        return std::nullopt;
    }
    for (const TSNode p : named_children(params)) {
        auto converted = convert_param(p);
        if (!converted) {
            return std::nullopt;
        }
        ast::Param param = std::move(*converted);
        // `f(void)` means no parameters.
        if (param.type.name == "void" && param.declarator.parts.empty() && param.declarator.name.empty() &&
            named_children(params).size() == 1) {
            break;
        }
        fn.params.push_back(std::move(param));
    }

    const std::uint32_t count = ts_node_child_count(current);
    for (std::uint32_t i = 0; i < count; ++i) {
        const TSNode child = ts_node_child(current, i);
        const std::string_view kind = kind_of(child);
        if (kind == "type_qualifier" && text(child) == "const") {
            fn.is_const = true;
        } else if (kind == "virtual_specifier") {
            fn.is_override = fn.is_override || text(child) == "override";
            fn.is_final = fn.is_final || text(child) == "final";
        } else if (kind == "requires_clause") {
            fn.requires_clause = std::make_shared<ast::Expr>(convert_clause(child));
        } else if (kind == "trailing_return_type") {
            if (fn.is_constructor) {  // `Box(const char*) -> Box<std::string>;`
                fn.is_guide = true;
                fn.is_constructor = false;
                fn.return_type.name = "auto";
            }
            if (fn.return_type.name != "auto" || !fn.declarator.parts.empty() || !convert_trailing_return(child, fn)) {
                return std::nullopt;
            }
        } else if (kind == "throw_specifier" || kind == "ref_qualifier") {
            return std::nullopt;
        }
        // noexcept is accepted and not checked
    }

    const TSNode default_value = field(node, "default_value");
    if (!ts_node_is_null(default_value)) {
        if (text(default_value) != "0") {
            return std::nullopt;
        }
        fn.is_pure = true;
    }
    fn.is_deleted = has_child_kind(node, "delete_method_clause");
    fn.is_defaulted = has_child_kind(node, "default_method_clause");
    fn.attributes = convert_attributes(node);

    for (const TSNode child : named_children(node)) {
        if (kind_of(child) != "field_initializer_list") {
            continue;
        }
        for (const TSNode init : named_children(child)) {
            ast::MemberInit mi;
            mi.range = range_of(init);
            auto parts = named_children(init);
            if (parts.size() != 2) {
                return std::nullopt;
            }
            if (has_child_kind(init, "...")) {  // `: Skills(skills)...`
                mi.expands = names_in(init);
            }
            // `std::logic_error(...)`, `Base<int>(...)`: a base named by its class name.
            ast::TypeSpec named;
            TSNode target = convert_scope(parts[0], named.scope, named.scope_class).value_or(TSNode{});
            const bool has_arguments = !ts_node_is_null(target) &&
                                       (kind_of(target) == "template_type" || kind_of(target) == "template_method");
            if (has_arguments) {
                auto args = convert_template_args(field(target, "arguments"));
                if (!args) {
                    return std::nullopt;
                }
                named.template_args = std::move(*args);
                named.empty_args = named.template_args.empty();
                target = field(target, "name");
            }
            if (ts_node_is_null(target) || !is_name_kind(kind_of(target))) {
                return std::nullopt;
            }
            mi.name = std::string(text(target));
            if (has_arguments) {
                named.name = mi.name;
                named.range = range_of(parts[0]);
                mi.type = std::make_shared<ast::TypeSpec>(std::move(named));
            }
            if (kind_of(parts[1]) == "argument_list") {
                auto args = convert_arguments(parts[1]);
                if (!args) {
                    return std::nullopt;
                }
                mi.args = std::move(*args);
            } else {
                mi.args.push_back(convert_expr(parts[1]));
            }
            fn.inits.push_back(std::move(mi));
        }
    }

    const TSNode body = field(node, "body");
    if (!ts_node_is_null(body)) {
        if (kind_of(body) != "compound_statement") {
            return std::nullopt;  // function-try-block
        }
        fn.body = std::make_unique<ast::Stmt>(make_stmt(body, convert_block(body)));
    }
    return fn;
}

bool TreeConverter::convert_trailing_return(TSNode node, ast::FunctionDecl& fn) const {
    const auto type = first_named_child(node);
    auto desc = type ? convert_type_desc(*type) : std::nullopt;
    if (!desc) {
        return false;
    }
    ast::TypeSpec& spec = desc->spec;  // with what is written before the function: `static constexpr auto`
    spec.is_static = fn.return_type.is_static;
    spec.is_inline = fn.return_type.is_inline;
    spec.is_constexpr = fn.return_type.is_constexpr;
    spec.is_consteval = fn.return_type.is_consteval;
    fn.return_type = std::move(spec);
    fn.declarator.parts = std::move(desc->declarator.parts);
    fn.trailing_return = true;
    return true;
}

std::optional<ast::TypeDesc> TreeConverter::convert_type_desc(TSNode node) const {
    if (ts_node_is_null(node) || kind_of(node) != "type_descriptor") {
        return std::nullopt;
    }
    ast::TypeDesc desc;
    auto spec = convert_type_spec(node);
    if (!spec) {
        return std::nullopt;
    }
    desc.spec = std::move(*spec);
    const TSNode declarator = field(node, "declarator");
    if (!ts_node_is_null(declarator) && !convert_declarator(declarator, desc.declarator)) {
        return std::nullopt;
    }
    return desc;
}

std::optional<std::vector<ast::TypeDesc>> TreeConverter::convert_template_args(TSNode list) const {
    if (ts_node_is_null(list)) {
        return std::nullopt;
    }
    std::vector<ast::TypeDesc> args;
    for (const TSNode argument : named_children(list)) {
        TSNode child = argument;
        std::vector<std::string> expands;
        if (kind_of(argument) == "parameter_pack_expansion") {  // `Ts...`
            child = field(argument, "pattern");
            expands = names_in(child);
        }
        if (kind_of(child) != "type_descriptor") {
            // A non-type template argument: `3`, `N + 1`. A name such as `N` mostly is a
            // type_descriptor, but not always: analysis tells a constant from a type.
            ast::TypeDesc value;
            auto expr = std::make_shared<ast::Expr>(convert_expr(child));
            const std::string_view kind = kind_of(child);
            const bool is_name = kind == "identifier" || kind == "qualified_identifier" || kind == "template_function";
            if (auto named = is_name ? convert_type_node(child) : std::nullopt) {
                value.spec = std::move(*named);
                value.value_reading = std::move(expr);
            } else {
                value.value = std::move(expr);
            }
            value.spec.range = range_of(child);
            value.expands = std::move(expands);
            args.push_back(std::move(value));
            continue;
        }
        auto desc = convert_type_desc(child);
        if (!desc) {
            return std::nullopt;
        }
        desc->expands = std::move(expands);
        const TSNode call = field(child, "declarator");
        if (!ts_node_is_null(call) && kind_of(call) == "abstract_function_declarator") {
            if (auto expr = abstract_as_expr(field(child, "type"), call)) {
                desc->value_reading = std::make_shared<ast::Expr>(std::move(*expr));
            }
        }
        args.push_back(std::move(*desc));
    }
    return args;
}

std::optional<ast::RecordDef> TreeConverter::convert_record(TSNode node) const {
    ast::RecordDef record;
    record.is_class = kind_of(node) == "class_specifier";
    const TSNode name = field(node, "name");
    if (ts_node_is_null(name)) {
        record.name = unnamed(node);
        record.name_range = range_of(ts_node_child(node, 0));
    } else {
        std::shared_ptr<ast::TypeSpec> scope_class;
        const auto last = convert_scope(name, record.scope, scope_class);
        TSNode own = last.value_or(TSNode{});
        if (last && kind_of(own) == "template_type") {  // `template <> struct Box<bool>`
            record.arguments = convert_template_args(field(own, "arguments"));
            own = record.arguments ? field(own, "name") : TSNode{};
        }
        if (ts_node_is_null(own) || scope_class || kind_of(own) != "type_identifier") {
            return std::nullopt;
        }
        record.name = std::string(text(own));
        record.name_range = range_of(name);
    }
    const ast::Access default_access = record.is_class ? ast::Access::Private : ast::Access::Public;

    for (const TSNode child : named_children(node)) {
        if (kind_of(child) == "virtual_specifier" && text(child) == "final") {
            record.is_final = true;
        }
        if (kind_of(child) != "base_class_clause") {
            continue;
        }
        ast::BaseSpec base;
        base.access = default_access;
        const std::uint32_t count = ts_node_child_count(child);
        for (std::uint32_t i = 0; i < count; ++i) {
            const TSNode part = ts_node_child(child, i);
            const std::string_view kind = kind_of(part);
            if (kind == "access_specifier") {
                const auto a = text(part);
                base.access = access_from(a);
            } else if (kind == "virtual") {
                base.is_virtual = true;
            } else if (kind == "type_identifier" || kind == "qualified_identifier" || kind == "template_type") {
                auto spec = convert_type_node(part);
                if (!spec) {
                    return std::nullopt;
                }
                base.name = std::string(text(part));
                base.range = range_of(part);
                base.type = std::move(*spec);
                record.bases.push_back(std::move(base));
                base = ast::BaseSpec{};
                base.access = default_access;
            } else if (kind == "..." && !record.bases.empty()) {  // `: Skills...`
                record.bases.back().expands = names_in(ts_node_prev_named_sibling(part));
            }
        }
    }

    record.attributes = convert_attributes(node);
    const TSNode body = field(node, "body");
    if (ts_node_is_null(body)) {
        record.has_body = false;
        return record;
    }
    ast::Access access = default_access;
    for (const TSNode member : named_children(body)) {
        const std::string_view kind = kind_of(member);
        if (kind == "access_specifier") {
            const auto a = text(member);
            access = access_from(a);
            continue;
        }
        if (kind == "function_definition") {
            auto fn = convert_function_decl(member, field(member, "declarator"));
            if (!fn) {
                return std::nullopt;
            }
            fn->access = access;
            record.methods.push_back(std::move(*fn));
            continue;
        }
        if (kind == "field_declaration" || kind == "declaration") {
            const auto declarators = children_with_field(member, "declarator");
            // `struct Node { ... };`, `enum { kSize = 4 };`, and also `struct Node { ... } first;`.
            const TSNode type_node = field(member, "type");
            if (!ts_node_is_null(type_node) && is_type_definition(type_node) &&
                (has_field(type_node, "body") || declarators.empty())) {
                if (!convert_member_type(type_node, access, record)) {
                    return std::nullopt;
                }
                if (declarators.empty()) {
                    continue;
                }
            }
            if (declarators.size() == 1 && is_function_declarator(declarators.front())) {
                auto fn = convert_function_decl(member, declarators.front());
                if (!fn) {
                    return std::nullopt;
                }
                fn->access = access;
                record.methods.push_back(std::move(*fn));
                continue;
            }
            ast::FieldDecl f;
            f.access = access;
            f.range = range_of(member);
            auto type = convert_type_spec(member, true);
            if (!type) {
                return std::nullopt;
            }
            f.type = std::move(*type);
            // Declarators and their default values come interleaved.
            const std::uint32_t count = ts_node_child_count(member);
            for (std::uint32_t i = 0; i < count; ++i) {
                const char* field_name = ts_node_field_name_for_child(member, i);
                if (field_name == nullptr) {
                    continue;
                }
                const TSNode part = ts_node_child(member, i);
                if (std::string_view(field_name) == "declarator") {
                    if (is_function_declarator(part)) {
                        return std::nullopt;
                    }
                    auto var = convert_var_declarator(part);
                    if (!var) {
                        return std::nullopt;
                    }
                    f.vars.push_back(std::move(*var));
                } else if (std::string_view(field_name) == "default_value" && !f.vars.empty()) {
                    auto& last = f.vars.back();
                    last.style = kind_of(part) == "initializer_list" ? ast::InitStyle::List : ast::InitStyle::Copy;
                    last.init = convert_expr_ptr(part);
                }
            }
            if (f.vars.empty()) {
                return std::nullopt;
            }
            record.fields.push_back(std::move(f));
            continue;
        }
        const TSNode templated = kind == "template_declaration" ? named_children(member).back() : TSNode{};
        const auto templated_names =
            ts_node_is_null(templated) ? std::vector<TSNode>{} : children_with_field(templated, "declarator");
        const bool template_type = !ts_node_is_null(templated) &&
                                   (is_type_definition(templated) || kind_of(templated) == "alias_declaration" ||
                                    (kind_of(templated) == "declaration" &&
                                     templated_names.size() == 1 &&  // `template <class T> int size = 3;`
                                     !is_function_declarator(templated_names.front())));
        const bool using_enum = kind == "using_declaration" && has_child_kind(member, "enum");
        if (kind == "alias_declaration" || kind == "type_definition" || template_type || using_enum) {
            if (!convert_member_type(member, access, record)) {
                return std::nullopt;
            }
            continue;
        }
        if (kind == "friend_declaration" ||
            (kind == "template_declaration" && kind_of(named_children(member).back()) == "friend_declaration")) {
            auto f = convert_friend(member);
            if (!f) {
                return std::nullopt;
            }
            auto* const fn = f->declaration ? std::get_if<ast::FunctionDef>(&f->declaration->node) : nullptr;
            if (fn != nullptr && fn->decl.is_defaulted && fn->decl.params.size() == 2) {
                // `friend bool operator==(const P&, const P&) = default;` is the member with the same parameter.
                fn->decl.params.erase(fn->decl.params.begin());
                fn->decl.is_const = true;
                fn->decl.access = ast::Access::Public;
                record.methods.push_back(std::move(fn->decl));
            } else {
                record.friends.push_back(std::move(*f));
            }
            continue;
        }
        if (kind == "template_declaration") {
            auto t = convert_method_template(member);
            if (!t) {
                return std::nullopt;
            }
            t->decl.access = access;
            record.method_templates.push_back(std::move(*t));
            continue;
        }
        const auto target = kind == "using_declaration" ? first_named_child(member) : std::nullopt;
        ast::MemberUsing u;
        const auto last = target ? convert_scope(*target, u.scope, u.scope_class) : std::nullopt;
        if (!last || u.scope.empty()) {
            return std::nullopt;
        }
        u.name = std::string(text(*last));
        u.access = access;
        u.range = range_of(member);
        record.usings.push_back(std::move(u));
    }
    return record;
}

bool TreeConverter::convert_member_type(TSNode node, ast::Access access, ast::RecordDef& record) const {
    std::vector<ast::Stmt> declared;
    convert_statement(node, declared);
    if (declared.size() != 1 || std::holds_alternative<ast::Unsupported>(declared.front().node)) {
        return false;
    }
    record.types.push_back(
        ast::MemberType{std::make_unique<ast::Stmt>(std::move(declared.front())), access, record.fields.size()});
    return true;
}

std::optional<ast::EnumDef> TreeConverter::convert_enum(TSNode node) const {
    ast::EnumDef e;
    const TSNode name = field(node, "name");
    if (!ts_node_is_null(name) && kind_of(name) != "type_identifier") {
        return std::nullopt;
    }
    e.name = ts_node_is_null(name) ? unnamed(node) : std::string(text(name));
    e.name_range = range_of(ts_node_is_null(name) ? ts_node_child(node, 0) : name);
    e.scoped = has_child_kind(node, "class") || has_child_kind(node, "struct");
    if (const TSNode base = field(node, "base"); !ts_node_is_null(base)) {
        e.base = convert_type_node(base);
        if (!e.base) {
            return std::nullopt;
        }
    }
    const TSNode body = field(node, "body");
    if (ts_node_is_null(body)) {
        e.has_body = false;
        return e;
    }
    for (const TSNode child : named_children(body)) {
        if (kind_of(child) != "enumerator") {
            return std::nullopt;
        }
        ast::Enumerator en;
        const TSNode en_name = field(child, "name");
        if (ts_node_is_null(en_name)) {
            return std::nullopt;
        }
        en.name = std::string(text(en_name));
        en.range = range_of(child);
        const TSNode value = field(child, "value");
        if (!ts_node_is_null(value)) {
            en.value = convert_expr_ptr(value);
        }
        e.enumerators.push_back(std::move(en));
    }
    return e;
}

// =============================================================================
// Expressions
// =============================================================================

ast::ExprPtr TreeConverter::convert_expr_ptr(TSNode node) const {
    return std::make_unique<ast::Expr>(convert_expr(node));
}

ast::Expr TreeConverter::unsupported_expr(TSNode node) const {
    return {range_of(node), FeatureScanner::scan(node, source_)};
}

ast::Expr TreeConverter::convert_expr(TSNode node) const {
    const std::string_view kind = kind_of(node);
    const SourceRange range = range_of(node);

    if (kind == "parenthesized_expression") {
        if (auto inner = first_named_child(node)) {
            ast::Expr expr = convert_expr(*inner);
            expr.parenthesized = true;
            return expr;
        }
        return unsupported_expr(node);
    }
    if (kind == "template_function" || kind == "template_type" ||
        (kind == "qualified_identifier" && has_template_name(node))) {
        // `Number<int>` used as a value: a concept applied to types.
        ast::CallExpr id;
        id.concept_id = true;
        const auto current = convert_scope(node, id.scope, id.scope_class);
        if (!current) {
            return unsupported_expr(node);
        }
        const TSNode name = field(*current, "name");
        auto targs = convert_template_args(field(*current, "arguments"));
        if (ts_node_is_null(name) || !targs) {
            return unsupported_expr(node);
        }
        id.callee = std::string(text(name));
        id.callee_range = range_of(name);
        id.empty_args = targs->empty();
        id.template_args = std::move(*targs);
        return {range, std::move(id)};
    }
    if (kind == "identifier" || kind == "qualified_identifier") {
        if (auto name = convert_name(node)) {
            return std::move(*name);
        }
        return unsupported_expr(node);
    }
    if (kind == "constraint_conjunction" || kind == "constraint_disjunction") {
        return convert_constraint(node);
    }
    if (kind == "requires_expression") {
        return convert_requires(node);
    }
    if (kind == "true" || kind == "false") {
        return {range, ast::BoolLiteral{kind == "true"}};
    }
    if (kind == "number_literal") {
        return convert_number(node);
    }
    if (kind == "char_literal") {
        const auto spelling = text(node);
        if (spelling.size() < 3 || spelling.front() != '\'' || spelling.back() != '\'') {
            return unsupported_expr(node);  // u8'x', L'x'
        }
        auto decoded = EscapeDecoder::decode(spelling.substr(1, spelling.size() - 2));
        if (!decoded || decoded->size() != 1) {
            return unsupported_expr(node);
        }
        check_escapes(node);
        return {range, ast::CharLiteral{static_cast<signed char>((*decoded)[0])}};
    }
    if (kind == "string_literal") {
        const auto spelling = text(node);
        if (spelling.size() < 2 || spelling.front() != '"' || spelling.back() != '"') {
            return unsupported_expr(node);
        }
        auto decoded = EscapeDecoder::decode(spelling.substr(1, spelling.size() - 2));
        if (!decoded) {
            return unsupported_expr(node);
        }
        check_escapes(node);
        return {range, ast::StringLiteral{std::move(*decoded)}};
    }
    if (kind == "raw_string_literal") {  // `R"(C:\new)"`, `R"end(a)b)end"`
        if (!text(node).starts_with('R')) {
            return unsupported_expr(node);  // u8R"(...)", LR"(...)"
        }
        std::string value;
        for (const TSNode part : named_children(node)) {
            if (kind_of(part) == "raw_string_content") {
                value = std::string(text(part));
            }
        }
        return {range, ast::StringLiteral{std::move(value)}};
    }
    if (kind == "concatenated_string") {
        std::string value;
        for (const TSNode part : named_children(node)) {
            auto piece = convert_expr(part);
            auto* str = std::get_if<ast::StringLiteral>(&piece.node);
            if (str == nullptr) {
                return unsupported_expr(node);
            }
            value += str->value;
        }
        return {range, ast::StringLiteral{std::move(value)}};
    }
    if (kind == "user_defined_literal") {
        return convert_user_literal(node);
    }
    if (kind == "nullptr" || (kind == "null" && text(node) == "nullptr")) {
        return {range, ast::NullptrLiteral{}};
    }
    if (kind == "null") {  // `NULL`: the integer 0, as in C++98
        ast::IntLiteral zero;
        zero.text = std::string(text(node));
        return {range, std::move(zero)};
    }
    if (kind == "this") {
        return {range, ast::ThisExpr{}};
    }
    if (kind == "call_expression") {
        return convert_call(node);
    }
    if (kind == "unary_expression" || kind == "pointer_expression") {
        const auto op = operator_of(node);
        const TSNode argument = field(node, "argument");
        std::optional<ast::UnaryOp> unary;
        if (op == "-") unary = ast::UnaryOp::Minus;
        if (op == "+") unary = ast::UnaryOp::Plus;
        if (op == "!" || op == "not") unary = ast::UnaryOp::Not;
        if (op == "~" || op == "compl") unary = ast::UnaryOp::BitNot;
        if (op == "&") unary = ast::UnaryOp::AddressOf;
        if (op == "*") unary = ast::UnaryOp::Deref;
        if (!unary || ts_node_is_null(argument)) {
            return unsupported_expr(node);
        }
        return {range, ast::UnaryExpr{*unary, convert_expr_ptr(argument)}};
    }
    if (kind == "binary_expression") {
        const auto op = binary_op(operator_of(node));
        const TSNode left = field(node, "left");
        const TSNode right = field(node, "right");
        if (!op || ts_node_is_null(left) || ts_node_is_null(right)) {
            return unsupported_expr(node);
        }
        return {range, ast::BinaryExpr{*op, convert_expr_ptr(left), convert_expr_ptr(right)}};
    }
    if (kind == "comma_expression") {
        const TSNode left = field(node, "left");
        const TSNode right = field(node, "right");
        if (ts_node_is_null(left) || ts_node_is_null(right)) {
            return unsupported_expr(node);
        }
        return {range, ast::BinaryExpr{ast::BinaryOp::Comma, convert_expr_ptr(left), convert_expr_ptr(right)}};
    }
    if (kind == "assignment_expression") {
        const auto op = operator_of(node);
        const TSNode left = field(node, "left");
        const TSNode right = field(node, "right");
        if (ts_node_is_null(left) || ts_node_is_null(right)) {
            return unsupported_expr(node);
        }
        ast::AssignExpr assign;
        if (op != "=") {
            assign.op = compound_assign_op(op);
            if (!assign.op) {
                return unsupported_expr(node);
            }
        }
        assign.lhs = convert_expr_ptr(left);
        assign.rhs = convert_expr_ptr(right);
        return {range, std::move(assign)};
    }
    if (kind == "update_expression") {
        const TSNode op = field(node, "operator");
        const TSNode argument = field(node, "argument");
        if (ts_node_is_null(op) || ts_node_is_null(argument)) {
            return unsupported_expr(node);
        }
        ast::IncDecExpr inc;
        inc.increment = kind_of(op) == "++";
        inc.prefix = ts_node_start_byte(op) < ts_node_start_byte(argument);
        inc.operand = convert_expr_ptr(argument);
        return {range, std::move(inc)};
    }
    if (kind == "conditional_expression") {
        const TSNode c = field(node, "condition");
        const TSNode t = field(node, "consequence");
        const TSNode e = field(node, "alternative");
        if (ts_node_is_null(c) || ts_node_is_null(t) || ts_node_is_null(e)) {
            return unsupported_expr(node);
        }
        return {range, ast::ConditionalExpr{convert_expr_ptr(c), convert_expr_ptr(t), convert_expr_ptr(e)}};
    }
    if (kind == "subscript_expression") {
        const TSNode base = field(node, "argument");
        TSNode index = field(node, "index");
        const TSNode indices = field(node, "indices");
        std::vector<TSNode> more;
        if (ts_node_is_null(index) && !ts_node_is_null(indices)) {
            const auto items = named_children(indices);
            if (items.empty()) {
                return unsupported_expr(node);
            }
            index = items.front();
            more.assign(items.begin() + 1, items.end());
        }
        if (ts_node_is_null(base) || ts_node_is_null(index)) {
            return unsupported_expr(node);
        }
        ast::SubscriptExpr subscript{convert_expr_ptr(base), convert_expr_ptr(index), {}};
        for (const TSNode extra : more) {
            subscript.more.push_back(convert_expr_ptr(extra));
        }
        return {range, std::move(subscript)};
    }
    if (kind == "field_expression") {
        const TSNode base = field(node, "argument");
        const TSNode member = field(node, "field");
        if (ts_node_is_null(base) || ts_node_is_null(member)) {
            return unsupported_expr(node);
        }
        if (operator_of(node) == ".*") {
            return {range, ast::Unsupported{"object.*pointer", {}}};
        }
        ast::MemberExpr m;
        if (kind_of(member) == "template_method") {
            const TSNode name = field(member, "name");
            auto targs = convert_template_args(field(member, "arguments"));
            if (ts_node_is_null(name) || !targs) {
                return unsupported_expr(node);
            }
            m.member = std::string(text(name));
            m.template_args = std::move(*targs);
        } else if (kind_of(member) == "field_identifier") {
            m.member = std::string(text(member));
        } else {
            return unsupported_expr(node);
        }
        m.base = convert_expr_ptr(base);
        m.member_range = range_of(member);
        m.arrow = operator_of(node) == "->";
        return {range, std::move(m)};
    }
    if (kind == "cast_expression") {
        auto type = convert_type_desc(field(node, "type"));
        const TSNode value = field(node, "value");
        if (!type || ts_node_is_null(value)) {
            return unsupported_expr(node);
        }
        return {range, ast::CastExpr{ast::CastKind::CStyle, std::move(*type), convert_expr_ptr(value)}};
    }
    if (kind == "compound_literal_expression") {
        // `Order{5, 2}`, `int{3}`, `std::vector<int>{1, 2}`: direct-list-initialization.
        const TSNode type = field(node, "type");
        const TSNode value = field(node, "value");
        if (ts_node_is_null(type) || ts_node_is_null(value) || kind_of(value) != "initializer_list") {
            return unsupported_expr(node);
        }
        std::optional<ast::TypeDesc> desc;
        if (kind_of(type) == "type_descriptor") {
            desc = convert_type_desc(type);  // C's `(T){...}`
        } else if (auto spec = convert_type_node(type)) {
            desc = ast::TypeDesc{std::move(*spec), {}, nullptr, nullptr, {}};
        }
        if (!desc) {
            return unsupported_expr(node);
        }
        return {range, ast::CastExpr{ast::CastKind::List, std::move(*desc), convert_expr_ptr(value)}};
    }
    if (kind == "parameter_pack_expansion") {
        const TSNode pattern = field(node, "pattern");
        return {range, ast::PackExpansion{std::make_shared<ast::Expr>(convert_expr(pattern)), names_in(pattern)}};
    }
    if (kind == "fold_expression") {
        return convert_fold(node);
    }
    if (kind == "sizeof_expression") {
        ast::SizeofExpr s;
        const TSNode type = field(node, "type");
        const TSNode value = field(node, "value");
        if (!ts_node_is_null(value) && has_child_kind(node, "...")) {
            s.pack = std::string(text(value));
        } else if (!ts_node_is_null(type)) {
            s.type = convert_type_desc(type);
            if (!s.type) {
                return unsupported_expr(node);
            }
        } else if (!ts_node_is_null(value)) {
            s.operand = convert_expr_ptr(value);
        } else {
            return unsupported_expr(node);
        }
        return {range, std::move(s)};
    }
    if (kind == "initializer_list") {
        ast::InitList list;
        std::vector<std::string> designators;
        bool designated = false;
        for (const TSNode child : named_children(node)) {
            if (kind_of(child) == "initializer_pair") {
                // `.x = 5` (C++20); nested (`.a.b`) and array (`[0]`) designators are C, not C++.
                const TSNode designator = field(child, "designator");
                const TSNode value = field(child, "value");
                if (ts_node_is_null(designator) || ts_node_is_null(value) ||
                    kind_of(designator) != "field_designator" || ts_node_named_child_count(child) != 2) {
                    return unsupported_expr(node);
                }
                const std::string name(text(designator));
                designators.push_back(name.substr(name.find_first_not_of(". \t")));
                list.elements.push_back(convert_expr(value));
                designated = true;
                continue;
            }
            designators.emplace_back();
            list.elements.push_back(convert_expr(child));
        }
        if (designated) {
            list.designators = std::move(designators);
        }
        return {range, std::move(list)};
    }
    if (kind == "new_expression") {
        return convert_new(node);
    }
    if (kind == "lambda_expression") {
        return convert_lambda(node);
    }
    if (kind == "delete_expression") {
        auto operand = first_named_child(node);
        if (!operand) {
            return unsupported_expr(node);
        }
        return {range, ast::DeleteExpr{has_child_kind(node, "["), convert_expr_ptr(*operand)}};
    }
    return unsupported_expr(node);
}

ast::Expr TreeConverter::convert_fold(TSNode node) const {
    const auto side = [&](const char* name) {  // in `(xs + ...)`, one of them is the `...`
        const TSNode found = field(node, name);
        return !ts_node_is_null(found) && ts_node_is_named(found) ? found : TSNode{};
    };
    const TSNode left = side("left");
    const TSNode right = side("right");
    std::optional<ast::BinaryOp> op;
    for (std::uint32_t i = 0; i < ts_node_child_count(node) && !op; ++i) {
        const TSNode child = ts_node_child(node, i);
        if (!ts_node_is_named(child)) {
            op = kind_of(child) == "," ? std::optional(ast::BinaryOp::Comma) : binary_op(kind_of(child));
        }
    }
    if (!op || (ts_node_is_null(left) && ts_node_is_null(right))) {
        return unsupported_expr(node);  // `(x += ... += xs)`
    }
    ast::FoldExpr fold;
    fold.op = *op;
    if (!ts_node_is_null(left)) {
        fold.left = convert_expr_ptr(left);
        fold.left_names = names_in(left);
    }
    if (!ts_node_is_null(right)) {
        fold.right = convert_expr_ptr(right);
        fold.right_names = names_in(right);
    }
    return {range_of(node), std::move(fold)};
}

std::vector<std::string> TreeConverter::names_in(TSNode node) const {
    std::vector<std::string> names;
    const auto visit = [&](const auto& self, TSNode n) -> void {
        const std::string_view kind = kind_of(n);
        const bool own = kind == "parameter_pack_expansion" || kind == "fold_expression" ||
                         (kind == "sizeof_expression" && has_child_kind(n, "..."));
        if (own) {
            return;  // what it repeats is its own
        }
        if (is_name_kind(kind) || kind == "namespace_identifier") {
            if (std::string name(text(n)); std::ranges::find(names, name) == names.end()) {
                names.push_back(std::move(name));
            }
        }
        for (const TSNode child : named_children(n)) {
            self(self, child);
        }
    };
    if (!ts_node_is_null(node)) {
        visit(visit, node);
    }
    return names;
}

bool TreeConverter::has_template_name(TSNode node) const {
    TSNode current = node;
    while (kind_of(current) == "qualified_identifier") {
        current = field(current, "name");
        if (ts_node_is_null(current)) {
            return false;
        }
    }
    return kind_of(current) == "template_function" || kind_of(current) == "template_type";
}

ast::Expr TreeConverter::convert_clause(TSNode clause) const {
    // Not by field: in `requires (…)`, the first thing that the "constraint" field names is the parenthesis.
    const auto parts = named_children(clause);
    return parts.empty() ? ast::Expr{} : convert_constraint(parts.front());
}

ast::Expr TreeConverter::convert_constraint(TSNode node) const {
    if (ts_node_is_null(node)) {
        return ast::Expr{};
    }
    const std::string_view kind = kind_of(node);
    if (kind == "constraint_conjunction" || kind == "constraint_disjunction") {
        ast::BinaryExpr b;
        b.op = kind == "constraint_conjunction" ? ast::BinaryOp::LogicalAnd : ast::BinaryOp::LogicalOr;
        b.lhs = std::make_unique<ast::Expr>(convert_constraint(field(node, "left")));
        b.rhs = std::make_unique<ast::Expr>(convert_constraint(field(node, "right")));
        return {range_of(node), std::move(b)};
    }
    return convert_expr(node);
}

ast::Expr TreeConverter::convert_requires(TSNode node) const {
    ast::RequiresExpr r;
    const TSNode params = field(node, "parameters");
    if (!ts_node_is_null(params)) {
        for (const TSNode p : named_children(params)) {
            auto param = convert_param(p);
            if (!param) {
                return unsupported_expr(node);
            }
            r.params.push_back(std::make_shared<ast::Param>(std::move(*param)));
        }
    }
    const TSNode seq = field(node, "requirements");
    for (const TSNode req : ts_node_is_null(seq) ? std::vector<TSNode>{} : named_children(seq)) {
        const std::string_view kind = kind_of(req);
        ast::Requirement out;
        out.range = range_of(req);
        const auto parts = named_children(req);
        if (kind == "simple_requirement") {
            if (parts.empty()) {
                continue;  // a stray `;`
            }
            out.expr = convert_expr_ptr(parts.front());
        } else if (kind == "compound_requirement") {
            if (parts.empty()) {
                return unsupported_expr(node);
            }
            out.kind = ast::Requirement::Kind::Compound;
            out.expr = convert_expr_ptr(parts.front());
            for (const TSNode part : parts) {
                if (kind_of(part) != "trailing_return_type") {
                    continue;
                }
                auto desc = first_named_child(part);
                auto spec = desc ? convert_type_desc(*desc) : std::nullopt;
                if (!spec) {
                    return unsupported_expr(node);
                }
                out.constraint = std::move(spec->spec);
            }
        } else if (kind == "type_requirement") {
            if (parts.empty()) {
                return unsupported_expr(node);
            }
            out.kind = ast::Requirement::Kind::Type;
            auto spec = convert_type_node(parts.front());
            if (!spec) {
                return unsupported_expr(node);
            }
            out.type.emplace();
            out.type->spec = std::move(*spec);
        } else {
            return unsupported_expr(node);
        }
        r.requirements.push_back(std::move(out));
    }
    return {range_of(node), std::move(r)};
}

std::optional<ast::Expr> TreeConverter::convert_name(TSNode node) const {
    ast::Identifier id;
    const auto last = convert_scope(node, id.scope, id.scope_class);
    if (!last || !is_name_kind(kind_of(*last))) {
        return std::nullopt;
    }
    id.name = std::string(text(*last));
    return ast::Expr{range_of(node), std::move(id)};
}

std::optional<std::vector<ast::Expr>> TreeConverter::convert_arguments(TSNode list) const {
    if (ts_node_is_null(list)) {
        return std::nullopt;
    }
    std::vector<ast::Expr> args;
    for (const TSNode arg : named_children(list)) {
        args.push_back(convert_expr(arg));
    }
    return args;
}

ast::Expr TreeConverter::convert_call(TSNode node) const {
    const SourceRange range = range_of(node);
    const TSNode callee = field(node, "function");
    auto args = convert_arguments(field(node, "arguments"));
    if (ts_node_is_null(callee) || !args) {
        return unsupported_expr(node);
    }
    const std::string_view kind = kind_of(callee);

    ast::CallExpr call;
    call.callee_range = range_of(callee);
    call.args = std::move(*args);

    const std::string_view word = text(callee);
    const bool sized = word == "short" || word == "long" || word == "unsigned" || word == "signed";  // `short(x)`
    if (kind == "identifier" && !sized) {
        call.callee = std::string(word);
        return {range, std::move(call)};
    }
    if (kind == "primitive_type" || kind == "sized_type_specifier" || sized) {
        // Functional cast: `int(x)`. `int()` is `int(0)`.
        if (call.args.empty()) {
            ast::IntLiteral zero;
            zero.text = "0";
            call.args.push_back({range, std::move(zero)});
        }
        if (call.args.size() != 1) {
            return unsupported_expr(node);
        }
        ast::CastExpr cast;
        cast.kind = ast::CastKind::Functional;
        auto spec = convert_type_node(callee);
        if (!spec) {
            return unsupported_expr(node);
        }
        cast.type.spec = std::move(*spec);
        cast.operand = std::make_unique<ast::Expr>(std::move(call.args.front()));
        return {range, std::move(cast)};
    }
    const auto last = convert_scope(callee, call.scope, call.scope_class);
    if (!last) {
        return unsupported_expr(node);
    }
    const TSNode name = *last;
    if (kind_of(name) == "identifier") {
        call.callee = std::string(text(name));
        return {range, std::move(call)};
    }
    if (kind_of(name) == "template_function") {
        const TSNode fname = field(name, "name");
        auto targs = convert_template_args(field(name, "arguments"));
        if (ts_node_is_null(fname) || !targs) {
            return unsupported_expr(node);
        }
        const auto spelling = text(fname);
        if (call.scope.empty() &&
            (spelling == "static_cast" || spelling == "dynamic_cast" || spelling == "const_cast")) {
            if (targs->size() != 1 || call.args.size() != 1) {
                return unsupported_expr(node);
            }
            ast::CastExpr cast;
            cast.kind = ast::CastKind::Const;
            if (spelling != "const_cast") {
                cast.kind = spelling == "static_cast" ? ast::CastKind::Static : ast::CastKind::Dynamic;
            }
            cast.type = std::move(targs->front());
            cast.operand = std::make_unique<ast::Expr>(std::move(call.args.front()));
            return {range, std::move(cast)};
        }
        if (spelling == "reinterpret_cast") {
            return unsupported_expr(node);
        }
        call.callee = std::string(spelling);
        call.empty_args = targs->empty();
        call.template_args = std::move(*targs);
        return {range, std::move(call)};
    }
    if (kind == "field_expression") {
        call.callee_expr = convert_expr_ptr(callee);
        return {range, std::move(call)};
    }
    if (!call.scope.empty()) {
        return unsupported_expr(node);
    }
    call.callee_expr = convert_expr_ptr(callee);
    return {range, std::move(call)};
}

ast::Expr TreeConverter::convert_new(TSNode node) const {
    const SourceRange range = range_of(node);
    if (has_field(node, "placement")) {
        return unsupported_expr(node);
    }
    ast::NewExpr n;
    auto spec = convert_type_node(field(node, "type"));
    if (!spec) {
        return unsupported_expr(node);
    }
    n.type.spec = std::move(*spec);
    if (has_const_between(ts_node_child(node, 0), field(node, "type"))) {
        n.type.spec.is_const = true;  // `new const Cow(3)`: see GrammarGaps
    }
    const TSNode declarator = field(node, "declarator");
    if (!ts_node_is_null(declarator)) {
        if (kind_of(declarator) != "new_declarator" || has_field(declarator, "declarator")) {
            return unsupported_expr(node);  // pointers in new-type, multidimensional arrays
        }
        const TSNode length = field(declarator, "length");
        if (ts_node_is_null(length)) {
            return unsupported_expr(node);
        }
        n.array_size = convert_expr_ptr(length);
    }
    const TSNode arguments = field(node, "arguments");
    if (!ts_node_is_null(arguments)) {
        n.has_parens = true;
        ast::Expr values = convert_expr(arguments);
        if (auto* const list = std::get_if<ast::InitList>(&values.node)) {  // `new Point{1, 2}`
            n.list = std::move(*list);
        } else {
            for (const TSNode arg : named_children(arguments)) {
                n.args.push_back(convert_expr(arg));
            }
        }
    }
    return {range, std::move(n)};
}

ast::Expr TreeConverter::convert_lambda(TSNode node) const {
    const SourceRange range = range_of(node);
    ast::LambdaExpr lambda;
    const TSNode captures = field(node, "captures");
    if (!ts_node_is_null(captures)) {
        bool reference = false;
        bool star = false;  // `*this`
        const std::uint32_t count = ts_node_child_count(captures);
        for (std::uint32_t i = 0; i < count; ++i) {
            const TSNode part = ts_node_child(captures, i);
            const std::string_view kind = kind_of(part);
            if (kind == "&") {
                reference = true;
            } else if (kind == "lambda_default_capture") {
                lambda.default_capture = text(part) == "&" ? '&' : '=';
            } else if (kind == "*") {
                star = true;
            } else if (kind == "this") {
                (star ? lambda.copies_this : lambda.captures_this) = true;
                star = false;
            } else if (kind == "identifier") {
                lambda.captures.push_back(
                    ast::LambdaCapture{std::string(text(part)), reference, nullptr, range_of(part)});
                reference = false;
            } else if (kind == "lambda_capture_initializer") {
                const TSNode left = field(part, "left");
                const TSNode right = field(part, "right");
                if (ts_node_is_null(left) || ts_node_is_null(right)) {
                    return unsupported_expr(node);
                }
                lambda.captures.push_back(
                    ast::LambdaCapture{std::string(text(left)), reference, convert_expr_ptr(right), range_of(part)});
                if (has_child_kind(part, "...")) {  // `[...ys = xs]`
                    lambda.captures.back().expands = names_in(right);
                }
                reference = false;
            } else if (kind == "parameter_pack_expansion" && kind_of(field(part, "pattern")) == "identifier") {
                const std::string name(text(field(part, "pattern")));
                lambda.captures.push_back(ast::LambdaCapture{name, reference, nullptr, range_of(part), {name}});
                reference = false;
            } else if (kind == "," || kind == "[" || kind == "]") {
                reference = false;
            } else {
                return unsupported_expr(node);
            }
        }
    }
    auto fn = std::make_shared<ast::FunctionDecl>();
    fn->range = range;
    fn->declarator.name = "operator()";
    fn->declarator.range = range;
    fn->return_type.name = "auto";
    fn->return_type.range = range;
    if (const TSNode params = field(node, "template_parameters"); !ts_node_is_null(params)) {
        auto converted = convert_template_params(params);
        if (!converted) {
            return unsupported_expr(node);
        }
        fn->template_params = std::move(*converted);
    }
    const TSNode declarator = field(node, "declarator");
    if (!ts_node_is_null(declarator)) {
        const TSNode params = field(declarator, "parameters");
        if (!ts_node_is_null(params)) {
            for (const TSNode p : named_children(params)) {
                auto param = convert_param(p);
                if (!param) {
                    return unsupported_expr(node);
                }
                fn->params.push_back(std::move(*param));
            }
        }
        const std::uint32_t count = ts_node_named_child_count(declarator);
        for (std::uint32_t i = 0; i < count; ++i) {
            const TSNode child = ts_node_named_child(declarator, i);
            if (kind_of(child) == "type_qualifier" && text(child) == "mutable") {
                lambda.is_mutable = true;
            } else if (kind_of(child) == "trailing_return_type") {
                if (!convert_trailing_return(child, *fn)) {
                    return unsupported_expr(node);
                }
                lambda.has_return_type = true;
            } else if (kind_of(child) == "requires_clause") {
                fn->requires_clause = std::make_shared<ast::Expr>(convert_clause(child));
            }
        }
    }
    const TSNode body = field(node, "body");
    if (ts_node_is_null(body) || kind_of(body) != "compound_statement") {
        return unsupported_expr(node);
    }
    fn->body = std::make_unique<ast::Stmt>(make_stmt(body, convert_block(body)));
    lambda.function = std::move(fn);
    return {range, std::move(lambda)};
}

void TreeConverter::check_escapes(TSNode literal) const {
    constexpr std::size_t enough = 10;  // after that many, the others would say nothing new
    for (const TSNode part : named_children(literal)) {
        if (kind_of(part) != "escape_sequence" || EscapeDecoder::exists(text(part))) {
            continue;
        }
        const SourceRange range = range_of(part);  // some code is converted twice, to see what it is
        const bool told = std::ranges::find(warnings_, range, &Diagnostic::range) != warnings_.end();
        if (!told && warnings_.size() < enough) {
            warnings_.push_back(detail::DiagnosticFactory::unknown_escape(range, text(part)));
        }
    }
}

ast::Expr TreeConverter::convert_number(TSNode node) const {
    const SourceRange range = range_of(node);
    const std::string_view spelling = text(node);
    // tree-sitter folds a leading sign into the literal (`-1`): C++ sees a
    // unary operator applied to `1`.
    if (!spelling.empty() && (spelling.front() == '-' || spelling.front() == '+')) {
        const bool minus = spelling.front() == '-';
        std::size_t skip = 1;
        while (skip < spelling.size() && (spelling[skip] == ' ' || spelling[skip] == '\t')) {
            ++skip;
        }
        ast::Expr inner = convert_number_text(spelling.substr(skip), range);
        return {range, ast::UnaryExpr{minus ? ast::UnaryOp::Minus : ast::UnaryOp::Plus,
                                      std::make_unique<ast::Expr>(std::move(inner))}};
    }
    return convert_number_text(spelling, range);
}

ast::Expr TreeConverter::convert_user_literal(TSNode node) const {
    const SourceRange range = range_of(node);
    const auto parts = named_children(node);
    if (parts.size() != 2) {
        return unsupported_expr(node);
    }
    ast::CallExpr call;
    call.callee_range = range;
    if (kind_of(parts[0]) != "number_literal") {
        // `"text"s` calls `operator""s("text", 4)`.
        call.callee = "operator\"\"" + std::string(text(parts[1]));
        call.args.push_back(convert_expr(parts[0]));
        if (const auto* string = std::get_if<ast::StringLiteral>(&call.args.front().node)) {
            ast::IntLiteral size;
            size.value = static_cast<std::int64_t>(string->value.size());
            size.text = std::to_string(size.value);
            size.is_unsigned = true;
            size.is_long = true;
            call.args.push_back(ast::Expr{range, std::move(size)});
        }
        return {range, std::move(call)};
    }
    // `100ms` calls `operator""ms(100)`, and `-100ms` is the opposite of that. Where the number ends is
    // looked for here: tree-sitter reads `100us` as `100u` and `s`.
    std::string_view spelling = text(node);
    const bool minus = spelling.front() == '-';
    const bool sign = minus || spelling.front() == '+';
    if (sign) {
        spelling.remove_prefix(std::min(spelling.find_first_not_of(" \t", 1), spelling.size()));
    }
    const std::size_t end = end_of_number(spelling);
    call.callee = "operator\"\"" + std::string(spelling.substr(end));
    call.args.push_back(convert_number_text(spelling.substr(0, end), range));
    if (auto* number = std::get_if<ast::IntLiteral>(&call.args.front().node)) {
        number->is_unsigned = true;  // `operator""ms(unsigned long long)`
        number->is_long = true;
    }
    ast::Expr value{range, std::move(call)};
    if (!sign) {
        return value;
    }
    return {range, ast::UnaryExpr{minus ? ast::UnaryOp::Minus : ast::UnaryOp::Plus,
                                  std::make_unique<ast::Expr>(std::move(value))}};
}

ast::Expr TreeConverter::convert_number_text(std::string_view spelling, SourceRange range) const {
    const auto feature = NodeFeatureMap::number_literal_feature(spelling);
    if (feature == Feature::FloatingPoint) {
        // Without digit separators (1'000.5) and the suffix (3.0f, 2.5L); in a
        // hexadecimal literal an `f` before the `p` exponent is a digit.
        std::string digits;
        for (const char c : spelling) {
            if (c != '\'') {
                digits.push_back(c);
            }
        }
        const bool hex = digits.size() > 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X');
        if (!hex || digits.find_first_of("pP") != std::string::npos) {
            while (!digits.empty() &&
                   (digits.back() == 'f' || digits.back() == 'F' || digits.back() == 'l' || digits.back() == 'L')) {
                digits.pop_back();
            }
        }
        const auto value = detail::NumberFormat::parse(digits);
        if (!value) {
            return {range, ast::Unsupported{"number_literal", {ast::FeatureUse{Feature::FloatingPoint, range}}}};
        }
        return {range, ast::FloatLiteral{*value, std::string(spelling)}};
    }
    ast::IntLiteral literal;
    literal.text = std::string(spelling);
    if (feature) {
        literal.requires_feature = ast::FeatureUse{*feature, range};
    }
    std::size_t end = spelling.size();
    while (end > 0 && std::string_view("uUlLzZ").find(spelling[end - 1]) != std::string_view::npos) {
        --end;
    }
    const auto suffix = spelling.substr(end);
    literal.is_unsigned = suffix.find_first_of("uU") != std::string_view::npos;
    literal.is_long = suffix.find_first_of("lL") != std::string_view::npos;
    literal.is_decimal = spelling.size() == 1 || spelling[0] != '0';
    if (auto value = IntegerLiteralParser::parse(spelling)) {
        literal.value = static_cast<std::int64_t>(*value);  // bits; values above INT64_MAX are negative here
    } else {
        literal.out_of_range = true;
    }
    return {range, std::move(literal)};
}

// =============================================================================
// Helpers
// =============================================================================

std::string_view TreeConverter::text(TSNode node) const noexcept {
    return text_of(node, source_);
}

std::string_view TreeConverter::operator_of(TSNode node) const noexcept {
    const TSNode op = field(node, "operator");
    return ts_node_is_null(op) ? std::string_view{} : text(op);
}

}  // namespace cppi::parse
