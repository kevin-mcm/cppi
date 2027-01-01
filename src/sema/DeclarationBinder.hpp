#pragma once

/// @file DeclarationBinder.hpp
/// @brief Binds declarations: variables (local and global), functions and their
/// overloads, structs and classes (layout, inheritance, virtual functions),
/// enums and type aliases.
///
/// Also registers what the host exposes.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/AnalysisContext.hpp"
#include "sema/BoundTree.hpp"
#include "sema/TypeResolver.hpp"

#include "ast/Stmt.hpp"

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace cppi::sema {

/// Binds every kind of declaration and owns what must happen once the whole
/// program is known (undefined functions, `main`, destructors of globals,
/// catch tables).
class DeclarationBinder {
public:
    /// @param ctx The shared analysis state.
    explicit DeclarationBinder(AnalysisContext& ctx) noexcept : ctx_(ctx) {}

    /// Makes the host's functions and enums visible to player code.
    void register_host();

    /// `int a = 1, b;` (local or, at the top level, global). Statements go to
    /// `*out`; a variable that needs destruction redirects `out` into a nested
    /// block whose cleanup destroys it.
    void bind_variables(const ast::DeclStmt& decl, SourceRange range, std::vector<BStmt>*& out);
    /// The variable of a range-based for, initialized from `element`.
    bool bind_loop_variable(const ast::DeclStmt& decl, BExprPtr element, SourceRange range, std::vector<BStmt>*& out);

    /// Declares or defines a function (or adds an overload).
    void bind_function(const ast::FunctionDecl& decl, SourceRange range);
    /// `out` receives the initialization of static data members (null when a
    /// class template is instantiated: static data members are not allowed there).
    void bind_record(const ast::RecordDef& def, SourceRange range, std::vector<BStmt>* out = nullptr);
    /// `enum` / `enum class`: declares the type and its enumerators.
    void bind_enum(const ast::EnumDef& def, SourceRange range);
    /// `typedef` / `using` alias.
    void bind_alias(const ast::AliasDecl& alias, SourceRange range);

    /// Marks the names a rejected statement would have declared, so later
    /// uses do not produce a cascade of errors.
    void poison(const ast::Stmt& stmt);

    /// End of the program: functions called but never defined, the call to
    /// `main` if the player wrote one, destructors of globals.
    void finish(std::vector<BStmt>& script);

    /// `Guard g(n);` parses like a function declaration; when some
    /// "parameter" cannot be a type (it names a variable or an enumerator, or
    /// is `true`, `false` or `nullptr`) it is really an object: returns that
    /// declaration (the prototype's object reading), or null.
    [[nodiscard]] const ast::DeclStmt* as_object_declaration(const ast::FunctionDecl& decl);

    /// A function that default-initializes `*this` for a class without
    /// constructors (members with constructors or default initializers, bases):
    /// `new T` and `new T[n]` run it on each object. Written on first use.
    /// `site`: the code that needs it, where errors in it are reported.
    [[nodiscard]] std::uint32_t implicit_default_constructor(std::uint32_t record, SourceRange site);

    /// The entry of BoundProgram::thrown for exceptions of `type`.
    [[nodiscard]] std::uint32_t thrown_index(TypeRef type);

    /// Destructors of globals, in reverse order of construction.
    [[nodiscard]] std::vector<BStmt>& global_cleanup() noexcept { return global_cleanup_; }

    /// Instantiates a function template's declaration (template parameters
    /// are already visible as types); returns its function id.
    /// Its body is not bound: see define_body().
    std::optional<std::uint32_t> instantiate_function(const ast::FunctionDecl& decl, std::string display,
                                                      const std::function<void(std::uint32_t)>& registered);
    /// What instantiate_method() needs to instantiate a generic lambda's operator().
    struct GenericLambda {
        /// The types of its `auto` parameters.
        const std::vector<TypeRef>* autos = nullptr;  ///< the types of its `auto` parameters
        /// Its operator() is const (not `mutable`).
        bool is_const = true;
        /// The return type is deduced from the body.
        bool deduce_return = false;
    };
    /// The same for a member function template of `record` (or, with
    /// `lambda`, the operator() of a generic lambda's closure class).
    std::optional<std::uint32_t> instantiate_method(std::uint32_t record, const ast::FunctionDecl& decl,
                                                    std::string display,
                                                    const std::function<void(std::uint32_t)>& registered,
                                                    const GenericLambda* lambda = nullptr);

    /// One variable a lambda captures.
    struct Capture {
        /// The captured variable.
        std::string name;
        /// Captured by reference.
        bool by_reference = false;
        TypeRef type = 0;       ///< the captured object's type
        bool is_const = false;  ///< by reference: the variable is const
    };
    /// Creates the closure class of a lambda and binds its operator();
    /// returns the class type.
    std::optional<TypeRef> bind_lambda(const ast::LambdaExpr& lambda, const std::vector<Capture>& captures,
                                       SourceRange range);

    /// The type of `&Class::function`: a class of its own, so the type says which function it is.
    /// @param function The member function, which is not static.
    /// @param range    Where the address is taken.
    TypeRef member_pointer(std::uint32_t function, SourceRange range);

    /// Creates a function entry (FunctionInfo + empty BoundFunction).
    std::uint32_t add_function(FunctionInfo info);
    /// The body of a defaulted operator== or operator<=> (C++20), written as
    /// statements and bound like the player's code; null after an error.
    const std::vector<ast::Stmt>* synthesize_comparison(std::uint32_t id);
    /// Binds a function's body (parameters, statements, implicit parts of
    /// constructors and destructors).
    void define_body(std::uint32_t id, const ast::FunctionDecl* decl);
    /// Places `this`, the result slot and the parameters of `id` in the frame, and names them.
    [[nodiscard]] std::vector<ParamSlot> bind_parameters(std::uint32_t id);
    /// What a constructor, destructor or implicit member function does before its written body.
    void bind_members_part(const FunctionInfo& info, const ast::FunctionDecl* decl, std::vector<BStmt>& out);
    /// Reports a path of `info` that returns nothing, unless its body `failed`; `main` returns 0.
    void check_returns(const FunctionInfo& info, bool failed, std::vector<BStmt>& out);
    /// True for `auto f() { ... }`: only the body says what it returns.
    [[nodiscard]] static bool deduces_return(const ast::FunctionDecl& decl);

    /// While set, bind_record leaves the bodies of the non-virtual member
    /// functions written in the class unbound and appends them here: a class
    /// template instance defines each one on first use ([temp.inst]), so a
    /// member some type does not support is an error only if it is used.
    std::vector<std::pair<std::uint32_t, const ast::FunctionDecl*>>*
        deferred_bodies =  // NOLINT(cppcoreguidelines-non-private-member-variables-in-classes)
        nullptr;

private:
    /// A resolved function signature.
    struct Signature {
        /// Return type.
        TypeRef return_type = 0;
        /// Parameters.
        std::vector<ParamInfo> params;
    };
    /// Resolves the return and parameter types of `decl`. Constructors and
    /// destructors have no return type (`constructor_like`).
    [[nodiscard]] std::optional<Signature> resolve_signature(const ast::FunctionDecl& decl, bool constructor_like,
                                                             bool deduced_return = false);
    /// True if both parameter lists have the same types (overloads vs.
    /// redeclarations).
    [[nodiscard]] bool same_params(const std::vector<ParamInfo>& a, const std::vector<ParamInfo>& b) const;
    /// `void Point::move() { ... }`: defines a member function declared in its class.
    void define_out_of_class(const ast::FunctionDecl& decl, SourceRange range);
    /// `std::pair p(1, 2.5);`: the class its initializer makes (C++17), or nullopt after reporting why.
    std::optional<ResolvedType> deduce_class(const ast::TypeSpec& spec, const ast::VarDeclarator& var);
    /// The names of `auto [a, b] = ...` refer into the hidden variable `whole`.
    bool bind_structured(const Symbol& whole, const ast::VarDeclarator& var, SourceRange range,
                         std::vector<BStmt>& out);
    /// Declares one variable and binds its initialization (`loop_element`: the
    /// element of a range-based for, if it is one).
    bool declare_variable(const ast::TypeSpec& spec, const ast::VarDeclarator& var, SourceRange range,
                          std::vector<BStmt>*& out, BExprPtr loop_element);

    // Static data members: globals named through their class.
    /// A static data member.
    struct StaticMember {
        /// The class it belongs to.
        std::uint32_t record = 0;
        std::string display;  ///< "Counter::count"
        /// Where it is declared.
        SourceRange range;
        bool defined = false;             ///< initialized in the class or by a definition outside it
        bool needs_construction = false;  ///< a class with constructors: only its definition builds it
    };
    /// Declares a static data member inside its class.
    bool declare_static_member(std::uint32_t record, const ast::FieldDecl& field, const ast::VarDeclarator& var,
                               std::vector<BStmt>* out);
    /// `static const long num = Num;` in an instance of a class template (only constants are supported).
    bool declare_template_constant(std::uint32_t record, const ast::FieldDecl& field, const ast::VarDeclarator& var,
                                   const std::string& display);
    /// `int Counter::count = 0;`: defines a static data member outside its class.
    bool define_static_member(const ast::TypeSpec& spec, const ast::VarDeclarator& var, SourceRange range,
                              std::vector<BStmt>*& out);
    /// Binds as if inside the class: its static members are visible and its private parts accessible.
    template <class F>
    auto in_class_scope(std::uint32_t record, F body);

    // Records
    /// Places the fields, bases and object headers of `record`.
    void layout_record(std::uint32_t record);
    /// Declares the destructor that a class without one needs, because of what it holds or of its bases.
    /// @param record The class.
    /// @param name   Its name, without `~`.
    /// @param range  Where the class is written.
    /// @return The function, whose body is still to be defined; nullopt if the class needs none.
    std::optional<std::uint32_t> declare_destructor(std::uint32_t record, const std::string& name, SourceRange range);
    /// Whether an argument of `T x(args);` can be the type of a parameter instead.
    [[nodiscard]] bool names_type(const ast::Expr& e) const;
    /// Whether `e` in `T(e)` can be the name of a parameter of type T: `a`, `a[3]`, `f(int)`.
    [[nodiscard]] bool names_parameter(const ast::Expr& e) const;
    /// Decides whether copies are plain cell copies and, if not, declares the
    /// implicit copy and move members ([class.copy.ctor], [class.copy.assign]);
    /// a copy that cannot exist is declared deleted. Their bodies are bound on
    /// first use (PendingBodies).
    void declare_copies(std::uint32_t record);
    /// The body of `function`, an implicit copy or move, waits for its first use:
    /// a class may hold something that cannot be copied as long as nobody copies it.
    void defer_copy(std::uint32_t function);
    /// How a function takes an object of its own class, if that is all it takes.
    enum class Takes : std::uint8_t { Other, Copy, Move };
    /// See Takes; `type` is the class.
    [[nodiscard]] Takes takes(const FunctionInfo& fn, TypeRef type) const;
    /// The constructor (operator=, if `assign`) of class `type` that takes a
    /// const object of the class (one about to go, if `move`) in an implicit
    /// member of `user`; nullopt if there is none, or it is deleted or not accessible.
    [[nodiscard]] std::optional<std::uint32_t> copier(TypeRef type, bool assign, bool move, std::uint32_t user) const;
    /// Builds the virtual tables of every polymorphic subobject of `record` and
    /// decides whether it is abstract.
    void build_dispatch(std::uint32_t record);
    /// Appends the polymorphic, non-virtual subobjects of `record` at `offset`
    /// (record, offset), each once.
    void collect_subobjects(std::uint32_t complete, std::uint32_t record, std::uint32_t offset,
                            std::vector<std::pair<std::uint32_t, std::uint32_t>>& out) const;
    /// The function that overrides `function` for the subobject of
    /// `target_record` at `target_offset` inside a complete `record`, and the
    /// offset of its class; nullopt if the subobject is not found.
    [[nodiscard]] std::optional<std::pair<std::uint32_t, std::uint32_t>> final_overrider(std::uint32_t record,
                                                                                         std::uint32_t offset,
                                                                                         std::uint32_t target_record,
                                                                                         std::uint32_t target_offset,
                                                                                         std::uint32_t function) const;
    /// True if `candidate` overrides `function`: same name and parameters, or
    /// both destructors.
    [[nodiscard]] bool overrides(std::uint32_t candidate, std::uint32_t function) const;

    // Exceptions: which catch clause takes which thrown type, once all are known.
    /// Fills CatchClauseInfo::matches.
    void resolve_catches();
    /// Cells from a complete `derived` object to its unique `base` subobject.
    [[nodiscard]] std::optional<std::uint32_t> base_offset(std::uint32_t derived, std::uint32_t base) const;
    /// Cells from a thrown object of type `thrown` to what a clause catching
    /// `caught` sees; nullopt if the clause does not catch it.
    [[nodiscard]] std::optional<std::uint32_t> catch_offset(TypeRef thrown, TypeRef caught) const;

    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// See global_cleanup().
    std::vector<BStmt> global_cleanup_;
    /// See member_pointer(): by function.
    std::map<std::uint32_t, TypeRef> member_pointers_;
    /// What gives their values to the static constants of class template instances.
    std::vector<BStmt> template_constants_;
    /// Static data members, by symbol.
    std::map<const Symbol*, StaticMember> statics_;
    /// The player's `main`, if declared.
    std::optional<std::uint32_t> main_;
    bool deduce_next_ = false;  ///< the next define_body deduces its return type
    /// Hidden variables declared so far: each structured binding has its own, even two that a macro wrote.
    std::uint32_t hidden_variables_ = 0;
    /// Bodies written for defaulted comparisons (kept: the bound tree points into them).
    std::deque<std::vector<ast::Stmt>> synthesized_;
    const std::vector<TypeRef>* generic_autos_ = nullptr;  ///< types for `auto` parameters being resolved
};

}  // namespace cppi::sema
