#pragma once

/// @file Stmt.hpp
/// @brief Statement and declaration nodes of the AST.
///
/// Declarations are statements too: in script mode, functions, structs and
/// statements share the top level.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "ast/Expr.hpp"
#include "ast/FeatureUse.hpp"
#include "ast/NodePtr.hpp"
#include "ast/Unsupported.hpp"

#include <cppi/SourceRange.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace cppi::ast {

/// Forward declaration: statements nest.
struct Stmt;
/// Owning pointer to a sub-statement (null when absent).
using StmtPtr = NodePtr<Stmt>;

// --- Declarations -------------------------------------------------------------------

/// How a variable is initialized: not at all, `= e`, `(args)` or `{...}`.
enum class InitStyle : std::uint8_t { None, Copy, Direct, List };

/// One name in a declaration: `x = 1` in `int x = 1, y;`.
struct VarDeclarator {
    /// Name, pointers, references and array bounds.
    Declarator declarator;
    /// Which initializer form is used.
    InitStyle style = InitStyle::None;
    ExprPtr init;            ///< Copy (`= e`) or List (`{...}`, as an InitList)
    std::vector<Expr> args;  ///< Direct (`(a, b)`)
    /// The whole declarator, with its initializer.
    SourceRange range;
};

/// A variable declaration: `const int x = 1, y;`.
struct DeclStmt {
    /// The type shared by every declarator.
    TypeSpec type;
    /// The names declared, in order.
    std::vector<VarDeclarator> vars;
};

/// Member access: `public`, `protected` or `private`.
enum class Access : std::uint8_t { Public, Protected, Private };

/// A function parameter: `const Point& p = {}`.
struct Param {
    /// Parameter type.
    TypeSpec type;
    /// Parameter name (may be empty) and modifiers.
    Declarator declarator;
    /// Default argument; null if none.
    ExprPtr default_value;
    /// The whole parameter.
    SourceRange range;
    bool is_pack = false;              ///< `Ts... args` (C++11): one for each element of the packs of its type
    std::vector<std::string> expands;  ///< a pack: what its type names
};

/// `x(1)` in a constructor's member initializer list.
struct MemberInit {
    /// The member (or base class, or delegated-to class) initialized.
    std::string name;
    /// The class, when it is written with its arguments: `Base<int>(3)`.
    std::shared_ptr<TypeSpec> type = nullptr;
    /// Where the initializer is written.
    SourceRange range;
    /// Constructor arguments.
    std::vector<Expr> args;
    /// `Skills(skills)...` (C++11): see TypeDesc::expands
    std::vector<std::string> expands = {};  // NOLINT(readability-redundant-member-init): most of them leave it out
};

/// A template type parameter: `class T`, `typename U = int`, `Number T`.
struct TemplateParam {
    /// The parameter's name.
    std::string name;
    /// Where the parameter is written.
    SourceRange range;
    std::optional<TypeDesc> default_type;  ///< `class U = int`, or the value of `int N = 3`
    std::optional<TypeSpec> constraint;    ///< `Number T` (C++20): the concept T must satisfy
    bool is_pack = false;                  ///< `class... Ts`, `int... Ns` (C++11)
};

/// The attributes that change what is reported (C++11): `[[nodiscard]] int count();`.
struct Attributes {
    bool nodiscard = false;   ///< a warning where the result is not used
    bool deprecated = false;  ///< a warning where it is used
    std::string reason;       ///< `[[deprecated("use count()")]]`
};

/// A function declaration or definition, free or member, with every
/// specifier the analyzer needs.
struct FunctionDecl {
    /// Declared return type (`auto` when deduced).
    TypeSpec return_type;
    bool trailing_return = false;           ///< `auto f(T x) -> decltype(x + 1)`: it can name the parameters
    bool is_guide = false;                  ///< `Box(const char*) -> Box<std::string>;`: a deduction guide (C++17)
    Declarator declarator;                  ///< name and return-type modifiers
    std::vector<std::string> scope;         ///< `Point::move` defined outside its class
    std::shared_ptr<TypeSpec> scope_class;  ///< `Box<T>::get`: see TypeSpec::scope_class
    /// Parameters, in order.
    std::vector<Param> params;
    std::vector<TemplateParam> template_params;  ///< of a lambda: `[]<class T>(T x) { ... }` (C++20)
    std::vector<MemberInit> inits;               ///< constructors only
    StmtPtr body;                                ///< null for a prototype
    /// `[[nodiscard]]`, `[[deprecated]]`.
    Attributes attributes;
    /// Access, for member functions.
    Access access = Access::Public;
    /// `virtual` given.
    bool is_virtual = false;
    bool is_pure = false;   ///< `= 0`
    bool is_const = false;  ///< `void f() const`
    /// `static` member function.
    bool is_static = false;
    /// `override` given.
    bool is_override = false;
    /// `final` given.
    bool is_final = false;
    /// A constructor.
    bool is_constructor = false;
    /// A destructor.
    bool is_destructor = false;
    bool is_conversion = false;  ///< `operator bool()`: the return type is the target type
    /// `explicit` given.
    bool is_explicit = false;
    bool is_deleted = false;                ///< `= delete` (C++11)
    bool is_defaulted = false;              ///< `= default` (C++11)
    std::shared_ptr<Expr> requires_clause;  ///< `T f(T x) requires C<T>` (C++20)
    /// A prototype that could also be an object with direct initialization
    /// (`std::vector<bool> seen(n * m, false);`): that reading, with every
    /// parameter written as an expression. Analysis picks one once names are known.
    std::shared_ptr<DeclStmt> object_reading;
    /// The whole declaration.
    SourceRange range;
};

/// One base class of a class: `public virtual Shape`.
struct BaseSpec {
    std::string name;  ///< as written, for messages
    /// Where the base is written.
    SourceRange range;
    TypeSpec type;  ///< `std::exception`, `Box<int>`
    /// Inheritance access.
    Access access = Access::Public;
    /// Virtual inheritance.
    bool is_virtual = false;
    std::vector<std::string> expands;  ///< `Skills...`: see TypeDesc::expands
};

/// A data member declaration: `int x = 0, y = 0;` inside a class.
struct FieldDecl {
    /// The type shared by every declarator.
    TypeSpec type;
    /// The fields declared, with their default member initializers.
    std::vector<VarDeclarator> vars;
    /// Access of the fields.
    Access access = Access::Public;
    /// The whole declaration.
    SourceRange range;
};

/// `template <class T> concept Number = ...;` (C++20)
struct ConceptDef {
    /// The concept's name.
    std::string name;
    /// Where the name is written.
    SourceRange name_range;
    /// The constraint expression the concept stands for.
    ExprPtr constraint;
};

/// `template <class T> T get() const;` inside a class.
struct MethodTemplate {
    /// The member template's parameters.
    std::vector<TemplateParam> params;
    ExprPtr requires_clause;  ///< `template <class T> requires C<T> ...`
    /// The member function itself.
    FunctionDecl decl;
};

/// `typedef int Score;` / `using Score = int;`
struct AliasDecl {
    /// The alias.
    std::string name;
    /// The type it stands for.
    TypeDesc type;
};

/// A type declared inside a class: `using value_type = T;`, `struct Node { ... };`,
/// `enum Color { ... };` or a class template; also `using enum Color;`.
struct MemberType {
    /// An AliasDecl, a RecordDef, an EnumDef, a TemplateDecl or a UsingDecl.
    StmtPtr declaration;
    /// Member access.
    Access access = Access::Public;
    /// How many declarations of data members (RecordDef::fields) are written before it.
    std::size_t fields_before = 0;
};

/// `friend class Barn;`, `friend int peek(const Cow& c);`: who else can use what is private in a class.
struct FriendDecl {
    /// A class: `friend class Barn;`, `friend Barn;`, `friend T;`.
    std::optional<TypeSpec> type;
    /// `friend class Barn;`: it also declares the class.
    bool declares_class = false;
    /// Otherwise a FunctionDef, maybe with its body, or the TemplateDecl of a function or of a class.
    StmtPtr declaration;
    /// The whole declaration.
    SourceRange range;
};

/// `using Base::grow;`, `using Base::Base;`: what a class takes from a base as its own.
struct MemberUsing {
    /// The base: `Base`, `farm::Base`, `Box<T>`.
    std::vector<std::string> scope;
    std::shared_ptr<TypeSpec> scope_class;  ///< see TypeSpec::scope_class
    /// The member, or the class again for its constructors.
    std::string name;
    /// The access that it has from here.
    Access access = Access::Public;
    /// The whole declaration.
    SourceRange range;
};

/// A `struct` or `class` definition (or forward declaration).
struct RecordDef {
    bool is_class = false;  ///< `class` (private by default) vs `struct`
    /// The class name.
    std::string name;
    /// Where the name is written.
    SourceRange name_range;
    /// `struct List::Node { ... };`, declared in its class and defined outside -> {"List"}.
    std::vector<std::string> scope;
    /// `template <> struct Box<bool> { ... };`: what it is written for.
    std::optional<std::vector<TypeDesc>> arguments;
    /// Base classes, in order.
    std::vector<BaseSpec> bases;
    /// Types declared inside the class, in declaration order.
    std::vector<MemberType> types;
    /// Data members, in declaration order.
    std::vector<FieldDecl> fields;
    /// Member functions, constructors and destructor.
    std::vector<FunctionDecl> methods;
    /// Member function templates.
    std::vector<MethodTemplate> method_templates;
    /// Its friends.
    std::vector<FriendDecl> friends;
    /// What it takes from its bases as its own.
    std::vector<MemberUsing> usings;
    /// `struct [[nodiscard]] Result { ... };`
    Attributes attributes;
    bool has_body = true;  ///< false for `struct P;`
    /// `final` given.
    bool is_final = false;
};

/// One enumerator: `Red` or `Red = 1`.
struct Enumerator {
    /// Enumerator name.
    std::string name;
    /// Explicit value; null to continue from the previous one.
    ExprPtr value;
    /// Where the enumerator is written.
    SourceRange range;
};

/// An `enum` or `enum class` definition.
struct EnumDef {
    /// Enum name; empty for `enum { ... };`.
    std::string name;
    /// Where the name is written.
    SourceRange name_range;
    bool scoped = false;  ///< enum class
    /// Enumerators, in order.
    std::vector<Enumerator> enumerators;
    std::optional<TypeSpec> base;  ///< `enum Color : unsigned char` (C++11): the type of its values
    bool has_body = true;          ///< false for `enum class Color;`
};

/// `template <typename T> ...` around a function or a struct/class.
struct TemplateDecl {
    /// Template parameters.
    std::vector<TemplateParam> params;
    /// The function or class being templated.
    StmtPtr inner;
    ExprPtr requires_clause;  ///< `template <class T> requires C<T>`
    /// A function template: what two declarations of the same one have in common, written in one way
    /// (the template's parameters are #0, #1..., the function's have no name).
    std::string signature;
};

// --- Statements ---------------------------------------------------------------------

/// An expression used as a statement: `harvest();`.
struct ExprStmt {
    /// The expression.
    Expr expr;
};

/// A compound statement: `{ ... }`.
struct Block {
    /// The statements, in order.
    std::vector<Stmt> statements;
};

/// The condition of if/while/switch: an expression, or a declaration
/// (`if (int n = count())`).
struct Condition {
    /// The declaration form; null for a plain expression.
    NodePtr<DeclStmt> decl;
    /// The expression form; null for a declaration.
    ExprPtr expr;
    /// Where the condition is written.
    SourceRange range;
};

/// `if (condition) then_stmt else else_stmt`.
struct IfStmt {
    /// `if constexpr` (C++17).
    bool is_constexpr = false;
    /// The condition.
    Condition condition;
    /// Runs when the condition is true.
    StmtPtr then_stmt;
    /// Runs otherwise; null without `else`.
    StmtPtr else_stmt;
};

/// `while (condition) body`.
struct WhileStmt {
    /// Checked before each iteration.
    Condition condition;
    /// The loop body.
    StmtPtr body;
};

/// `do body while (condition);`.
struct DoWhileStmt {
    /// The loop body, run at least once.
    StmtPtr body;
    /// Checked after each iteration.
    ExprPtr condition;
};

/// `for (init; condition; update) body`.
struct ForStmt {
    StmtPtr init;  ///< declaration or expression statement, may be null
    /// Checked before each iteration; null loops forever.
    ExprPtr condition;
    /// Evaluated after each iteration; may be null.
    ExprPtr update;
    /// The loop body.
    StmtPtr body;
};

/// `for (int x : values)` (C++11).
struct RangeForStmt {
    /// The loop variable.
    DeclStmt variable;
    /// The range iterated over.
    ExprPtr range_expr;
    /// The loop body.
    StmtPtr body;
};

/// `break;`
struct BreakStmt {};
/// `continue;`
struct ContinueStmt {};

/// `return;` or `return value;`.
struct ReturnStmt {
    /// The returned value; null for `return;`.
    ExprPtr value;
};

/// `throw value;`, or `throw;` (rethrow the exception being handled) when value is null.
struct ThrowStmt {
    /// The thrown value; null for `throw;`.
    ExprPtr value;
};

/// `catch (const std::exception& e) { ... }`; `catch (...)` has no parameter.
struct CatchClause {
    /// The caught parameter; empty for `catch (...)`.
    std::optional<Param> param;
    /// The handler.
    StmtPtr body;
    /// The whole clause.
    SourceRange range;
};

/// `try { ... } catch (...) { ... }`.
struct TryStmt {
    /// The protected block.
    StmtPtr body;
    /// Handlers, tried in order.
    std::vector<CatchClause> catches;
};

/// One `case value:` or `default:` label and the statements after it.
struct SwitchCase {
    ExprPtr value;  ///< null for `default:`
    /// Where the label is written.
    SourceRange range;
    /// Statements up to the next label.
    std::vector<Stmt> statements;
};

/// `switch (condition) { case ...: ... }`.
struct SwitchStmt {
    /// The value switched on.
    Condition condition;
    /// Declarations before the first label: `using enum Color;`.
    std::vector<Stmt> declarations;
    /// Labels, in source order.
    std::vector<SwitchCase> cases;
};

/// `static_assert(condition, "message");` (C++11).
struct StaticAssert {
    /// Must be a true constant expression.
    ExprPtr condition;
    /// Message shown when it fails; may be empty.
    std::string message;
};

/// A function declaration or definition used as a statement.
struct FunctionDef {
    /// The function.
    FunctionDecl decl;
};

/// Forward declaration: namespaces contain statements.
struct Stmt;

/// `namespace geo { ... }`
struct NamespaceDef {
    /// Namespace name.
    std::string name;
    /// Where the name is written.
    SourceRange name_range;
    /// The namespace's declarations.
    std::vector<Stmt> body;
    bool is_inline = false;  ///< `inline namespace v2` or one without a name: its names are also of the one around
};

/// `namespace animals = farm::animals;`: another name for a namespace.
struct NamespaceAlias {
    /// The new name.
    std::string name;
    /// Where the new name is written.
    SourceRange name_range;
    /// The namespace: {"farm", "animals"}.
    std::vector<std::string> target;
};

/// `using namespace std;` (a directive), `using std::swap;` (a declaration) or `using enum Color;`.
struct UsingDecl {
    /// `using namespace` (true) or a using-declaration (false).
    bool directive = false;
    bool is_enum = false;  ///< `using enum Color;` (C++20): every enumerator
    /// Qualifiers before the name: `std::chrono` -> {"std"}.
    std::vector<std::string> scope;
    /// The namespace or the name brought into scope.
    std::string name;
};

/// A statement node: its source range, the features it uses, and one of the
/// node types above.
struct Stmt {
    /// The whole statement in the source.
    SourceRange range;
    /// Language features this statement uses itself, excluding nested
    /// statements (they carry their own). Checked before analysis.
    std::vector<FeatureUse> uses;
    /// The node itself.
    std::variant<ExprStmt, DeclStmt, Block, IfStmt, WhileStmt, DoWhileStmt, ForStmt, RangeForStmt, BreakStmt,
                 ContinueStmt, ReturnStmt, SwitchStmt, StaticAssert, FunctionDef, RecordDef, EnumDef, AliasDecl,
                 TemplateDecl, NamespaceDef, NamespaceAlias, UsingDecl, ThrowStmt, TryStmt, ConceptDef, Unsupported>
        node;
};

}  // namespace cppi::ast
