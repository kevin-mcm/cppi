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
    /// An object that the program does not name, with the `value`: where a range starts or ends.
    /// Returns its name, which only the compiler can write and debuggers do not show.
    std::optional<std::string> declare_hidden(BExprPtr value, SourceRange range, std::vector<BStmt>*& out);

    /// Declares or defines a function (or adds an overload).
    void bind_function(const ast::FunctionDecl& decl, SourceRange range);
    /// Functions of a class that are still to be bound, with the declaration that has their body
    /// (null for the ones that the compiler writes).
    using Bodies = std::vector<std::pair<std::uint32_t, const ast::FunctionDecl*>>;
    /// The class that a type being bound is a member of.
    struct Membership {
        /// The class.
        std::uint32_t record = 0;
        /// Receives the bodies of the type, which see the whole class: they are bound when it is complete.
        Bodies* bodies = nullptr;
    };
    /// `out` receives the initialization of static data members (null when a class template is
    /// instantiated: they get their values before the script starts).
    void bind_record(const ast::RecordDef& def, std::vector<BStmt>* out = nullptr, const Membership* member = nullptr);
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

    /// Destructors of the objects with static storage, in reverse order of construction. Called once,
    /// when everything is bound.
    [[nodiscard]] std::vector<BStmt> global_cleanup();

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

    /// The class that `spec`, a class template without its arguments, is for what initializes `var`.
    std::optional<ResolvedType> deduce_class(const ast::TypeSpec& spec, const ast::VarDeclarator& var);
    /// The same for the arguments `written`; `braced`: between braces, as in `std::vector{1, 2, 3}`.
    std::optional<ResolvedType> deduce_class(const ast::TypeSpec& spec, const std::vector<const ast::Expr*>& written,
                                             bool braced);
    /// The types of the parameters of `decl` and the one of its result; nullopt, reported, if one is wrong.
    [[nodiscard]] std::optional<std::pair<std::vector<TypeRef>, TypeRef>> signature(const ast::FunctionDecl& decl);
    /// `template <> void Box<int>::show() { ... }`: `record` is that Box<int>.
    bool specialize_method(std::uint32_t record, const ast::FunctionDecl& decl);
    /// `template <> int Counter<int>::count = 5;`: `record` is that Counter<int>.
    bool specialize_static(std::uint32_t record, const ast::TypeSpec& spec, const ast::VarDeclarator& var);
    /// The instance `name` of a variable template, whose parameters are visible: it gets its value before
    /// the script starts. A poisoned symbol after an error.
    [[nodiscard]] Symbol template_variable(const ast::DeclStmt& decl, const std::string& name);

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
    /// Adds to class `record` a constructor that is not written: the one that `info` inherits or, if it
    /// inherits none, a default constructor.
    void add_implicit_constructor(std::uint32_t record, FunctionInfo info, SourceRange range);
    /// The body of a defaulted operator== or operator<=> (C++20), written as
    /// statements and bound like the player's code; null after an error.
    const std::vector<ast::Stmt>* synthesize_comparison(std::uint32_t id);
    /// Binds a function's body (parameters, statements, implicit parts of
    /// constructors and destructors).
    void define_body(std::uint32_t id, const ast::FunctionDecl* decl);
    /// Binds the body of a function of the library when the program uses it: most programs use few of them.
    void define_when_used(std::uint32_t id, const ast::FunctionDecl* decl);
    /// Places `this`, the result slot and the parameters of `id` in the frame, and names them.
    [[nodiscard]] std::vector<ParamSlot> bind_parameters(std::uint32_t id);
    /// What a constructor, destructor or implicit member function does before its written body, which goes
    /// where `out` ends up.
    void bind_members_part(const FunctionInfo& info, const ast::FunctionDecl* decl, std::vector<BStmt>*& out);
    /// Reports a path of `info` that returns nothing, unless its body `failed`; `main` returns 0.
    void check_returns(const FunctionInfo& info, bool failed, std::vector<BStmt>& out);
    /// True for `auto f() { ... }`: only the body says what it returns.
    [[nodiscard]] static bool deduces_return(const ast::FunctionDecl& decl);

    /// While set, bind_record leaves the bodies of the non-virtual member
    /// functions written in the class unbound and appends them here: a class
    /// template instance defines each one on first use ([temp.inst]), so a
    /// member some type does not support is an error only if it is used.
    Bodies* deferred_bodies =  // NOLINT(cppcoreguidelines-non-private-member-variables-in-classes)
        nullptr;

    /// The function of class `record` that `decl`, written outside it, defines (its body is still to be
    /// bound); nullopt after reporting that there is none, or that it is defined already. `defining`:
    /// false if `decl` only names it (`friend int Barn::count(const Cow& c);`).
    std::optional<std::uint32_t> find_declared(std::uint32_t record, const ast::FunctionDecl& decl,
                                               bool defining = true);
    /// `Engine::~Engine() = default;`, for the member function `id`. True if that is a copy or a move,
    /// which are not bound like the others.
    bool define_default(std::uint32_t id);
    /// `template <class T> int Counter<T>::count = 0;`, for the instance `record`.
    void define_template_static(std::uint32_t record, const ast::TypeSpec& spec, const ast::VarDeclarator& var);

private:
    /// A resolved function signature.
    struct Signature {
        /// Return type.
        TypeRef return_type = 0;
        /// Parameters.
        std::vector<ParamInfo> params;
    };
    /// True if the value of `expr` is not known until the program runs: it calls a function that is not
    /// `constexpr`, or reads a variable that can change.
    [[nodiscard]] bool varies(const BExpr& expr) const;
    /// What `statements` store from `first` on is for a `constexpr` or `constinit` variable: the values that are known
    /// now are computed now, and those that depend on what the program does are mistakes.
    void compute_now(std::vector<BStmt>& statements, std::size_t first);
    /// Declares an enum, or finds it if it is declared already; nullopt after reporting an error.
    [[nodiscard]] std::optional<TypeRef> declare_enum(const ast::EnumDef& def);
    /// Resolves the return and parameter types of `decl`. Constructors and
    /// destructors have no return type (`constructor_like`).
    /// @param decl             The declaration.
    /// @param constructor_like It has no return type.
    /// @param deduced_return   Its body decides the return type.
    /// @param outside_of       The class of a function defined outside it: its names are visible after
    ///                         the function's own name ([basic.scope.class]).
    [[nodiscard]] std::optional<Signature> resolve_signature(const ast::FunctionDecl& decl, bool constructor_like,
                                                             bool deduced_return = false,
                                                             std::optional<std::uint32_t> outside_of = std::nullopt);
    /// The type that `decl` says it returns; nullopt after reporting why it is invalid.
    [[nodiscard]] std::optional<TypeRef> return_type_of(const ast::FunctionDecl& decl);
    /// Declares `decl` in the current namespace, and defines it if it has a body. `known`: it has to be
    /// declared there already (`void farm::grow() { ... }`).
    void declare_function(const ast::FunctionDecl& decl, bool known);
    /// The function `name` of the namespace `scope` with the parameters `params`, if it is declared:
    /// also one that only a friend declaration names.
    [[nodiscard]] std::optional<std::uint32_t> find_function(Scope& scope, const std::string& name,
                                                             const std::vector<ParamInfo>& params) const;
    /// Is one of the functions of `symbol` the host's, with the parameters `params`?
    [[nodiscard]] bool takes_host_function(const Symbol& symbol, const std::vector<ParamInfo>& params) const;
    /// Another declaration of the function `id`. False after reporting that it does not match, or that
    /// both define it.
    bool declare_again(std::uint32_t id, const ast::FunctionDecl& decl, const Signature& sig);
    /// A new function that is not a member of a class.
    std::uint32_t new_function(const ast::FunctionDecl& decl, const Signature& sig);
    /// True if both parameter lists have the same types (overloads vs.
    /// redeclarations).
    [[nodiscard]] bool same_params(const std::vector<ParamInfo>& a, const std::vector<ParamInfo>& b) const;
    /// `void Point::move() { ... }`: defines a member function declared in its class.
    void define_out_of_class(const ast::FunctionDecl& decl, SourceRange range);
    /// `std::pair p(1, 2.5);`: the class its initializer makes (C++17), or nullopt after reporting why.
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
        bool by_template = false;         ///< what defines it is the class template, for all its instances
        bool specialized = false;         ///< this instance has its own definition
    };
    /// Declares a static data member inside its class.
    bool declare_static_member(std::uint32_t record, const ast::FieldDecl& field, const ast::VarDeclarator& var,
                               std::vector<BStmt>* out, bool instance = false);
    /// Binds what gives their values to the static data members of instances of class templates.
    /// An instance can be made in the middle of any function, so that runs before the script:
    /// `bind` adds it to the vector it receives, and returns false after an error.
    template <class F>
    bool before_script(F bind);
    /// Declares a static data member without an initializer in its class: its definition gives the value.
    Symbol* reserve_static_member(std::uint32_t record, const ast::FieldDecl& field, const ast::VarDeclarator& var,
                                  std::vector<BStmt>& out);
    /// `int Counter::count = 0;`: defines a static data member outside its class.
    bool define_static_member(const ast::TypeSpec& spec, const ast::VarDeclarator& var, SourceRange range,
                              std::vector<BStmt>*& out);
    /// Gives its value to the static data member `member` with its definition outside the class.
    bool initialize_static_member(Symbol& member, const ast::TypeSpec& spec, const ast::VarDeclarator& var,
                                  std::vector<BStmt>& out);

    // Records
    /// The class that `def` declares or defines in the current scope; nullopt after reporting why not.
    std::optional<std::uint32_t> declare_record(const ast::RecordDef& def, const Membership* member);
    /// Finds the base classes of `record`.
    void bind_bases(std::uint32_t record, const ast::RecordDef& def);
    /// Binds the data members and the types of `record`, in the order they are written.
    void bind_fields(std::uint32_t record, const ast::RecordDef& def, std::vector<BStmt>* out, Bodies& bodies);
    /// Binds a type declared inside `record`.
    void bind_member_type(std::uint32_t record, const ast::MemberType& type, std::vector<BStmt>* out, Bodies& bodies);
    /// Declares a variable. `lasting`: it has static storage.
    bool declare_object(const ast::TypeSpec& spec, const ast::VarDeclarator& var, SourceRange range,
                        std::vector<BStmt>*& out, BExprPtr loop_element, bool lasting);
    /// An object of the global area that the program does not name.
    [[nodiscard]] static BExprPtr global_cell(std::uint32_t offset, TypeRef type = TypeTable::kInt,
                                              std::uint32_t cells = 1);
    /// Leaves `cleanup` for the end of the program; `out` is where the object has just been constructed.
    void destroy_at_exit(std::vector<BStmt> cleanup, SourceRange range, std::vector<BStmt>& out);
    /// `static int calls = 0;` in a function, whose initialization is `statements`: done before the program
    /// starts if it is constant, and otherwise the first time that it gets here.
    void initialize_once(std::vector<BStmt> statements, SourceRange range, std::vector<BStmt>& out);
    /// Declares the friends of `record`; the functions defined in the class are added to `bodies`.
    void declare_friends(std::uint32_t record, const ast::RecordDef& def, Bodies& bodies);
    /// `friend class Barn;`, `friend Barn;`.
    void befriend_class(std::uint32_t record, const ast::FriendDecl& decl);
    /// `friend int peek(const Cow& c);`.
    void befriend_function(std::uint32_t record, const ast::FunctionDecl& decl, SourceRange range, Bodies& bodies);
    /// Declares the member functions of `record`; the ones to define are added to `bodies`.
    void declare_methods(std::uint32_t record, const ast::RecordDef& def, Bodies& bodies);
    /// Finds the virtual functions of `record`: declared so, or because they override one of a base.
    void find_virtual_functions(std::uint32_t record);
    /// A defaulted `operator<=>` also declares a defaulted `operator==` if the class has none
    /// ([class.compare.default]).
    void declare_default_equality(std::uint32_t record, SourceRange range, Bodies& bodies);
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
    /// What destroys each object with static storage, in the order in which they are bound.
    std::vector<std::vector<BStmt>> exits_;
    /// Some are static local variables: only running the program tells the order.
    bool exits_vary_ = false;
    /// See member_pointer(): by function.
    std::map<std::uint32_t, TypeRef> member_pointers_;
    /// See before_script().
    std::vector<BStmt> before_script_;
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
