#pragma once

/// @file TreeConverter.hpp
/// @brief Adapter: converts tree-sitter's concrete syntax tree into cppi's AST.
///
/// Assumes the tree has already passed the SyntaxChecker. Constructs the
/// converter does not understand become ast::Unsupported nodes that list the
/// language features they use, so the analyzer can explain them.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "ast/Expr.hpp"
#include "ast/Stmt.hpp"
#include "ast/TranslationUnit.hpp"

#include <cppi/Diagnostic.hpp>

#include <tree_sitter/api.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cppi::parse {

/// Converts a tree-sitter-cpp syntax tree (already checked for syntax
/// errors) into the AST. Constructs it cannot represent become
/// ast::Unsupported nodes; helpers returning std::optional return nullopt for
/// such constructs.
class TreeConverter {
public:
    /// @param source The source text the tree was parsed from (must outlive the
    /// converter).
    TreeConverter(std::string_view source, std::vector<Diagnostic>& warnings) noexcept
        : source_(source), warnings_(warnings) {}

    /// Converts the whole program from the tree's root.
    [[nodiscard]] ast::TranslationUnit convert_unit(TSNode root) const;
    /// Converts one top-level item, appending what it declares or does.
    void convert_into(TSNode node, std::vector<ast::Stmt>& out) const { convert_statement(node, out); }

private:
    // --- Statements ---------------------------------------------------------
    /// Converts a statement or declaration, appending the result(s) to `out`.
    void convert_statement(TSNode node, std::vector<ast::Stmt>& out) const;
    /// A statement node at `node`'s range, with the features the statement uses.
    template <typename Node>
    [[nodiscard]] ast::Stmt make_stmt(TSNode node, Node payload) const;
    /// An Unsupported statement explaining which features `node` uses.
    [[nodiscard]] ast::Stmt unsupported_stmt(TSNode node) const;
    /// `namespace farm::animals { ... }`, `inline namespace v2 { ... }`, `namespace { ... }`.
    [[nodiscard]] std::optional<ast::Stmt> convert_namespace(TSNode node) const;
    /// The names in `farm::animals`.
    [[nodiscard]] std::vector<std::string> namespace_path(TSNode node) const;
    /// `using namespace std;`, `using std::swap;`, `using enum Color;`.
    [[nodiscard]] std::optional<ast::Stmt> convert_using(TSNode node) const;
    /// `if (int n = count(); n > 3)` (C++17): a block with what `holder` declares first, and then `stmt`.
    [[nodiscard]] ast::Stmt with_initializer(TSNode node, TSNode holder, ast::Stmt stmt) const;
    /// The attributes of a declaration that change what is reported.
    [[nodiscard]] ast::Attributes convert_attributes(TSNode node) const;
    /// The body of an `if`, a loop, etc. as one statement (several become a block).
    [[nodiscard]] ast::StmtPtr convert_child_statement(TSNode node) const;
    /// `{ ... }`.
    [[nodiscard]] ast::Block convert_block(TSNode node) const;
    /// The condition of `if`, `while` or `switch`: expression or declaration.
    [[nodiscard]] ast::Condition convert_condition(TSNode node) const;
    /// `if` / `if constexpr`, with its `else`.
    [[nodiscard]] std::optional<ast::Stmt> convert_if(TSNode node) const;
    /// A classic `for` loop.
    [[nodiscard]] std::optional<ast::Stmt> convert_for(TSNode node) const;
    /// A range-based `for` loop.
    [[nodiscard]] std::optional<ast::Stmt> convert_range_for(TSNode node) const;
    /// `switch` and its case labels.
    [[nodiscard]] std::optional<ast::Stmt> convert_switch(TSNode node) const;
    /// A declaration: variables, a function prototype, a class or an enum.
    void convert_declaration(TSNode node, std::vector<ast::Stmt>& out) const;
    /// A function definition, free or member.
    [[nodiscard]] std::optional<ast::Stmt> convert_function_definition(TSNode node) const;
    /// `template <...>` around a function, class, alias or concept.
    [[nodiscard]] std::optional<ast::Stmt> convert_template(TSNode node) const;
    /// `template <class T> requires C<T>`, with nothing inside yet.
    [[nodiscard]] std::optional<ast::TemplateDecl> convert_template_head(TSNode node) const;
    /// See ast::TemplateDecl::signature. `function`: its declaration, inside `node`.
    [[nodiscard]] std::string signature_of(TSNode node, TSNode function,
                                           const std::vector<ast::TemplateParam>& params) const;
    /// `friend class Barn;`, `template <class T> friend void show(const T& t);`.
    [[nodiscard]] std::optional<ast::FriendDecl> convert_friend(TSNode node) const;
    /// What a requires-clause asks for, as an expression.
    [[nodiscard]] ast::Expr convert_clause(TSNode clause) const;
    /// A constraint (`C<T> && D<T>`, `requires ...`) as an expression.
    [[nodiscard]] ast::Expr convert_constraint(TSNode node) const;
    /// A requires-expression.
    [[nodiscard]] ast::Expr convert_requires(TSNode node) const;
    /// True if the (possibly qualified) name ends in a template-id (`f<int>`).
    [[nodiscard]] bool has_template_name(TSNode node) const;
    /// `(args + ...)` and the other three forms of a fold.
    [[nodiscard]] ast::Expr convert_fold(TSNode node) const;
    /// The names in `node` that can be packs to repeat: not those of an expansion inside it.
    [[nodiscard]] std::vector<std::string> names_in(TSNode node) const;
    /// One function parameter.
    [[nodiscard]] std::optional<ast::Param> convert_param(TSNode p) const;
    /// `try` and its `catch` clauses.
    [[nodiscard]] std::optional<ast::Stmt> convert_try(TSNode node) const;
    /// A template parameter list.
    [[nodiscard]] std::optional<std::vector<ast::TemplateParam>> convert_template_params(TSNode node) const;
    /// The `const`, `*` and `&` of `class U = const T*`, where `type` is the `T`: see GrammarGaps.
    void complete_default_type(TSNode type, ast::TypeDesc& desc) const;
    /// True if the program has a `const` between two nodes, which the grammar did not get.
    [[nodiscard]] bool has_const_between(TSNode first, TSNode second) const;
    /// A member function template inside a class.
    [[nodiscard]] std::optional<ast::MethodTemplate> convert_method_template(TSNode node) const;
    /// `using Name = Type;`.
    [[nodiscard]] std::optional<ast::Stmt> convert_alias(TSNode node) const;
    /// `typedef Type Name;`.
    [[nodiscard]] std::optional<ast::Stmt> convert_typedef(TSNode node) const;

    // --- Declarations -------------------------------------------------------
    /// The type and specifiers (`const`, `static`...) of declaration `decl`.
    [[nodiscard]] std::optional<ast::TypeSpec> convert_type_spec(TSNode decl, bool is_field = false) const;
    /// A type node alone: a name, a template-id, a qualified name, `auto`...
    [[nodiscard]] std::optional<ast::TypeSpec> convert_type_node(TSNode type) const;
    /// Reads what comes before the last name of `farm::Barn<int>::size`, and returns that name.
    /// See TypeSpec::scope and TypeSpec::scope_class.
    [[nodiscard]] std::optional<TSNode> convert_scope(TSNode node, std::vector<std::string>& scope,
                                                      std::shared_ptr<ast::TypeSpec>& scope_class) const;
    /// Fills `out` from a declarator: name, pointers, references, array bounds.
    /// Returns false if the declarator is unsupported.
    [[nodiscard]] bool convert_declarator(TSNode node, ast::Declarator& out) const;
    /// One declarator of a variable declaration, with its initializer.
    [[nodiscard]] std::optional<ast::VarDeclarator> convert_var_declarator(TSNode node) const;
    /// A function declaration from its declaration node and function declarator.
    [[nodiscard]] std::optional<ast::FunctionDecl> convert_function_decl(TSNode node, TSNode declarator) const;
    /// `-> std::vector<T>&` after the parameters: the return type of `fn`; false if unsupported.
    [[nodiscard]] bool convert_trailing_return(TSNode node, ast::FunctionDecl& fn) const;
    /// The name of a function declarator (`f`, `~T`, `operator+`); false if unsupported.
    bool name_function(TSNode name, ast::FunctionDecl& fn) const;
    /// A complete type as written in a cast, `sizeof` or a template argument.
    [[nodiscard]] std::optional<ast::TypeDesc> convert_type_desc(TSNode node) const;
    /// A template argument list (types only).
    [[nodiscard]] std::optional<std::vector<ast::TypeDesc>> convert_template_args(TSNode list) const;
    /// A `struct` or `class` specifier, with its members.
    [[nodiscard]] std::optional<ast::RecordDef> convert_record(TSNode node) const;
    /// Adds a type declared inside a class to `record`; false if it is unsupported.
    [[nodiscard]] bool convert_member_type(TSNode node, ast::Access access, ast::RecordDef& record) const;
    /// An `enum` or `enum class` specifier.
    [[nodiscard]] std::optional<ast::EnumDef> convert_enum(TSNode node) const;
    /// True if the declarator declares a function.
    [[nodiscard]] bool is_function_declarator(TSNode node) const;
    /// For `T name(args);` (the most vexing parse), the object-declaration
    /// reading; null when the declaration can only be a function.
    [[nodiscard]] std::shared_ptr<ast::DeclStmt> convert_object_reading(TSNode node, TSNode declarator) const;
    /// A parameter declaration read as an expression (`kWidth * kHeight`).
    [[nodiscard]] std::optional<ast::Expr> param_as_expr(TSNode param) const;
    /// Every parameter written as an expression, or nullopt if some is only a declaration.
    [[nodiscard]] std::optional<std::vector<ast::Expr>> params_as_args(TSNode params) const;
    /// A type that is also a name: `North`, `farm::kWidth`, `true`.
    [[nodiscard]] std::optional<ast::Expr> type_as_name(TSNode type) const;
    /// A type and what follows it that is also a call: `twice(a)`, `std::max<int>(a, b)`, `int(a)`.
    [[nodiscard]] std::optional<ast::Expr> type_as_call(TSNode type, SourceRange range,
                                                        std::vector<ast::Expr> args) const;
    /// A type followed by calls and subscripts: `twice(a)`, `grid[2][3]`, `row(1)[2]`.
    [[nodiscard]] std::optional<ast::Expr> abstract_as_expr(TSNode type, TSNode declarator) const;
    /// `name(args)` read as an object with direct initialization.
    [[nodiscard]] std::optional<ast::VarDeclarator> convert_object_declarator(TSNode declarator) const;
    /// A declarator read as an expression.
    [[nodiscard]] std::optional<ast::Expr> declarator_as_expr(TSNode declarator) const;

    // --- Expressions --------------------------------------------------------
    /// Any expression; Unsupported if it cannot be represented.
    [[nodiscard]] ast::Expr convert_expr(TSNode node) const;
    /// convert_expr() on the heap; null for a null node.
    [[nodiscard]] ast::ExprPtr convert_expr_ptr(TSNode node) const;
    /// An Unsupported expression explaining which features `node` uses.
    [[nodiscard]] ast::Expr unsupported_expr(TSNode node) const;
    /// A number literal node.
    [[nodiscard]] ast::Expr convert_number(TSNode node) const;
    /// Gives a warning for each escape of `literal` that has no meaning, like `"\_"`.
    void check_escapes(TSNode literal) const;
    /// A number literal from its spelling: integer or floating point.
    [[nodiscard]] ast::Expr convert_number_text(std::string_view spelling, SourceRange range) const;
    /// A literal with the suffix of a program or of the library: `100ms`, `"text"s`.
    [[nodiscard]] ast::Expr convert_user_literal(TSNode node) const;
    /// A call expression.
    [[nodiscard]] ast::Expr convert_call(TSNode node) const;
    /// An identifier, possibly qualified (`Color::Red`).
    [[nodiscard]] std::optional<ast::Expr> convert_name(TSNode node) const;
    /// An argument list.
    [[nodiscard]] std::optional<std::vector<ast::Expr>> convert_arguments(TSNode list) const;
    /// A `new` expression.
    [[nodiscard]] ast::Expr convert_new(TSNode node) const;
    /// A lambda expression.
    [[nodiscard]] ast::Expr convert_lambda(TSNode node) const;

    // --- Helpers ------------------------------------------------------------
    /// The source text of `node`.
    [[nodiscard]] std::string_view text(TSNode node) const noexcept;
    /// The text of `node`'s `operator` field ("" if none).
    [[nodiscard]] std::string_view operator_of(TSNode node) const noexcept;

    /// The source text.
    std::string_view source_;
    /// What may be a mistake, as the compilers say.
    std::vector<Diagnostic>& warnings_;
};

}  // namespace cppi::parse
