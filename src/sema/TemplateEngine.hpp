#pragma once

/// @file TemplateEngine.hpp
/// @brief Templates: function templates (with argument deduction) and class
/// templates, instantiated on demand where they were declared, with the
/// template parameters bound to concrete types.
///
/// Each instance is an ordinary function or class afterwards.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/AnalysisContext.hpp"
#include "sema/BoundTree.hpp"
#include "sema/TemplateInfo.hpp"

#include "ast/Expr.hpp"
#include "ast/Stmt.hpp"

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace cppi::sema {

/// Declares templates and instantiates them on demand (functions, classes,
/// member function templates, generic lambdas), and evaluates concepts.
class TemplateEngine {
public:
    /// @param ctx The shared analysis state.
    explicit TemplateEngine(AnalysisContext& ctx) noexcept : ctx_(ctx) {}

    /// Registers `template <...> ...` (a function or class template); `member_of`: inside this class.
    bool declare(const ast::TemplateDecl& decl, SourceRange range,
                 std::optional<std::uint32_t> member_of = std::nullopt);
    /// `template <class T> friend class Box;`, `template <class T> friend void show(const T& t);` in `record`.
    void befriend(std::uint32_t record, const ast::TemplateDecl& decl, SourceRange range);
    /// `friend class Box<int>;` in `record`.
    void befriend_instance(std::uint32_t record, const ast::TypeSpec& spec);
    /// The call operator of the generic lambda class `record`.
    void declare_generic_lambda(std::uint32_t record, const ast::FunctionDecl& decl, std::size_t autos,
                                std::vector<Scope*> home, bool is_const, bool deduce_return);
    /// Registers a member function template of `record`.
    void declare_member(std::uint32_t record, const ast::MethodTemplate& method);
    /// Key of a record's constructor templates in `RecordInfo::method_templates`.
    static constexpr std::string_view kConstructorKey = "<constructor>";
    /// Instances of the member function templates `name` of `record` (or of
    /// its closest base that has them) that can take `args`.
    [[nodiscard]] std::vector<Callee> member_candidates(std::uint32_t record, const std::string& name,
                                                        const std::vector<ast::TypeDesc>& explicit_descs,
                                                        const std::vector<BExprPtr>& args, SourceRange range);
    /// The same for arguments that are only looked at (an operator's operand).
    [[nodiscard]] std::vector<Callee> member_candidates(std::uint32_t record, const std::string& name,
                                                        const std::vector<ast::TypeDesc>& explicit_descs,
                                                        const std::vector<const BExpr*>& args, SourceRange range);
    /// Instances of the constructor templates of `record` that can take `args`
    /// (candidates next to its ordinary constructors). Not for copying the class itself.
    [[nodiscard]] std::vector<Callee> constructor_candidates(std::uint32_t record, const std::vector<BExprPtr>& args,
                                                             SourceRange range);
    [[nodiscard]] std::vector<Callee> constructor_candidates(std::uint32_t record,
                                                             const std::vector<const BExpr*>& args, SourceRange range);
    /// Does `record` (or a base) have member function templates called `name`?
    /// The name of the library class template `type` is an instance of ("optional"), or empty.
    [[nodiscard]] std::string_view library_class_name(TypeRef type) const;
    [[nodiscard]] bool has_member_template(std::uint32_t record, std::string_view name) const;
    /// Instances of the function templates of `symbol` whose template arguments
    /// deduce from `args`: candidates next to its ordinary overloads, for a
    /// call `f(x)` or an operator `a < b`.
    [[nodiscard]] std::vector<Callee> function_candidates(const Symbol& symbol, const std::vector<const BExpr*>& args,
                                                          SourceRange range);
    /// True if every template of `symbol` is a function template (no class
    /// template or concept), so ordinary functions may share its name.
    [[nodiscard]] bool function_templates_only(const Symbol& symbol) const;

    /// `Box<int>`, `std::vector<int>`.
    [[nodiscard]] std::optional<TypeRef> instantiate_type(const ast::TypeSpec& spec);
    /// True if `spec` is the name of a class template without its `<...>` (`std::pair`).
    [[nodiscard]] bool lacks_arguments(const ast::TypeSpec& spec);
    /// The instance of the class template `spec` whose constructor takes `args`: `std::pair(1, 2.5)`
    /// is a `std::pair<int, double>` (C++17). `braced`: the arguments come in a list, `{1, 2, 3}`.
    [[nodiscard]] std::optional<TypeRef> deduce_class(const ast::TypeSpec& spec, const std::vector<BExprPtr>& args,
                                                      bool braced);
    /// `max<int>(a, b)` or `max(a, b)` for a function template.
    [[nodiscard]] BExprPtr call(const ast::CallExpr& call, std::vector<BExprPtr> args, SourceRange range);
    /// "text": an array of chars in static storage.
    [[nodiscard]] BExprPtr string_literal(const ast::StringLiteral& literal, SourceRange range);

    // --- C++20 concepts -------------------------------------------------------
    /// `Number<int>` as a value: true or false, known at compile time.
    [[nodiscard]] BExprPtr concept_value(const ast::CallExpr& id, SourceRange range);
    /// Does `first` (followed by `spec`'s own template arguments) satisfy the
    /// concept named by `spec`? `{ e } -> std::convertible_to<T>` asks this.
    [[nodiscard]] std::optional<bool> concept_holds(const ast::TypeSpec& spec, TypeRef first, SourceRange range);
    /// Binds `expr` as a condition without reporting anything: true only if it
    /// is valid and constantly true.
    [[nodiscard]] bool holds(const ast::Expr& expr);

    /// `__cppi_is_same<A, B>()`, `__cppi_is_integral<T>()`...: the answer, or nullopt if `name` is not one.
    [[nodiscard]] std::optional<bool> type_trait(const std::string& name, const std::vector<TypeRef>& types) const;

    /// The class template and arguments `type` was instantiated from.
    [[nodiscard]] std::optional<std::pair<std::uint32_t, std::vector<TypeRef>>> origin(TypeRef type) const;
    /// True if template `id` is the standard library's template `name`.
    [[nodiscard]] bool is_library_template(std::uint32_t id, std::string_view name) const;
    /// `std::name<args...>`, a class template of the standard library
    /// (`for (int x : {1, 2})` needs std::initializer_list<int>).
    [[nodiscard]] std::optional<TypeRef> instantiate_library(std::string_view name, const std::vector<TypeRef>& args,
                                                             SourceRange range);
    /// The class type `name<descs...>` names, through `symbol`.
    [[nodiscard]] std::optional<TypeRef> instantiate_named(Symbol* symbol, const std::vector<ast::TypeDesc>& descs,
                                                           const std::string& name, SourceRange range);

private:
    /// What the body of a template's instance needs to be bound on first use.
    struct PendingBody {
        std::uint32_t template_id = 0;        ///< the template (for a member of a class template, the class)
        std::vector<TypeRef> args;            ///< its arguments
        std::optional<TypeRef> type;          ///< the class instance, for its members
        std::string library_entry;            ///< its name in notes, if it is the library's ("std::sort<P>")
        std::vector<std::string> names = {};  ///< its names for the parameters, if it was defined outside the class
        std::vector<Scope*> home = {};        ///< what is visible there, if that is not where the template is declared
    };
    /// The function template of `symbol` declared with `signature`, if there is one.
    [[nodiscard]] std::optional<std::uint32_t> find_function(const Symbol* symbol, const std::string& signature) const;
    /// Another declaration of the function template `id`: its definition, or the same again.
    bool declare_again(std::uint32_t id, const ast::TemplateDecl& decl, SourceRange range);
    /// Leaves the body of the instance `function` of the function template `id` for its first use.
    void defer_instance(std::uint32_t id, const std::vector<TypeRef>& args, std::uint32_t function);
    /// The instance of a class template that `name<descs...>` names: the template and the arguments written.
    [[nodiscard]] std::optional<std::pair<std::uint32_t, std::vector<TypeRef>>> named_instance(
        Symbol* symbol, const std::vector<ast::TypeDesc>& descs, const std::string& name, SourceRange range);
    /// `template <class T> T Box<T>::get() { ... }`, `template <class T> int Box<T>::count = 0;`: the
    /// definition of a member of the class template `owner` names.
    bool define_outside(const ast::TemplateDecl& decl, const ast::TypeSpec& owner, const std::string& member,
                        SourceRange range);
    /// Gives the instance `type` of class template `id` a member defined outside the template.
    void define_in_instance(std::uint32_t id, const std::vector<TypeRef>& args, TypeRef type,
                            const ast::TemplateDecl& decl);
    /// The definition outside the class of a member function template.
    bool define_member(const ast::TemplateDecl& decl, const ast::FunctionDecl& fn, SourceRange range);
    /// Leaves the body of `function` for its first use.
    void defer_body(std::uint32_t function, const ast::FunctionDecl* decl, PendingBody pending);
    /// The type that the alias template `id` names with `args`.
    std::optional<TypeRef> instantiate_alias(std::uint32_t id, const std::vector<TypeRef>& args, SourceRange range);
    /// display() for a new instance of `t`, or nullopt after giving up (E0243) if one
    /// more is too much: templates that need one another without end.
    [[nodiscard]] std::optional<std::string> name_instance(const TemplateInfo& t, const std::vector<TypeRef>& args,
                                                           SourceRange range);
    /// Gives up on `t` (E0243).
    void give_up(const TemplateInfo& t, SourceRange range) const;
    /// Instances made so far.
    std::size_t instances_ = 0;
    /// Instances in one program: two versions that need two more each never end,
    /// however short the chains are.
    static constexpr std::size_t kMaxInstances = 10000;
    /// Types one inside another in a template argument (`Box<Box<Box<int>>>`: 3).
    static constexpr std::uint32_t kMaxTypeDepth = 128;
    /// Longest name of an instance: `pair<T, T>` inside itself doubles it each time.
    static constexpr std::size_t kMaxName = 1U << 16;
    /// Cells of a class made of classes inside classes, more than kDeepType: the
    /// same doubling.
    static constexpr std::uint32_t kMaxDeepCells = 1U << 16;
    /// See kMaxDeepCells.
    static constexpr std::uint32_t kDeepType = 8;

    /// Template parameter name -> deduced type.
    using Bindings = std::map<std::string, TypeRef, std::less<>>;

    /// The template argument `desc` for parameter `index` of `t`: a type, or for a
    /// non-type parameter a template_value() of the constant it denotes.
    [[nodiscard]] std::optional<TypeRef> template_arg(const TemplateInfo& t, std::size_t index,
                                                      const ast::TypeDesc& desc);
    /// The instance of function template `id` for `args` (made on first use).
    template <class F>
    std::optional<std::uint32_t> as_candidate(const ast::FunctionDecl& decl, bool others, F instantiate);
    [[nodiscard]] std::optional<std::uint32_t> instantiate_function(std::uint32_t id, const std::vector<TypeRef>& args,
                                                                    SourceRange range);
    /// What calling a `callable` with one `argument` returns (`__call_result<F, A>`).
    [[nodiscard]] std::optional<TypeRef> call_result(TypeRef callable, TypeRef argument, SourceRange range);
    /// The instance of class template `id` for `args` (made on first use).
    [[nodiscard]] std::optional<TypeRef> instantiate_class(std::uint32_t id, const std::vector<TypeRef>& args,
                                                           SourceRange range);
    /// The instance of member function template `id` for `args`.
    [[nodiscard]] std::optional<std::uint32_t> instantiate_method(std::uint32_t id, const std::vector<TypeRef>& args,
                                                                  SourceRange range);
    /// Template ids of the member function templates `name` visible in `record`.
    [[nodiscard]] const std::vector<std::uint32_t>* member_templates(std::uint32_t record, std::string_view name) const;
    /// Deduces the template arguments of a function template for `args`.
    [[nodiscard]] std::optional<std::vector<TypeRef>> deduce_all(const TemplateInfo& t, const ast::FunctionDecl& decl,
                                                                 const std::vector<TypeRef>& explicit_args,
                                                                 const std::vector<const BExpr*>& args);
    /// The concept template a name refers to, or nullopt.
    [[nodiscard]] std::optional<std::uint32_t> find_concept(const std::vector<std::string>& scope,
                                                            const std::string& name);
    /// True if concept `id` holds for `args` (memoized).
    [[nodiscard]] bool evaluate_concept(std::uint32_t id, const std::vector<TypeRef>& args);
    /// Why `args` do not meet `t`'s constraints ("Number", "requires-clause"), or nullopt if they do.
    [[nodiscard]] std::optional<std::string> unsatisfied(const TemplateInfo& t, const std::vector<TypeRef>& args,
                                                         SourceRange range);
    /// Collects a template's constraints; false (after reporting) if one does not name a concept.
    bool collect_constraints(TemplateInfo& info, const std::vector<ast::TemplateParam>& params,
                             const ast::Expr* requires_clause, const ast::Expr* trailing, SourceRange range);
    /// While muted (a trial), an instance whose code had errors is forgotten,
    /// so a real use later instantiates it again and reports them.
    template <class Cache, class Key>
    void forget_if_failed(Cache& cache, const Key& key, std::size_t errors_before) const;
    /// The default of the template parameter after `previous` (`class U = int`).
    [[nodiscard]] std::optional<TypeRef> default_arg(const TemplateInfo& t, const std::vector<TypeRef>& previous);
    /// Deduces template arguments from one parameter and its argument.
    bool deduce(const TemplateInfo& t, const ast::TypeSpec& spec, const ast::Declarator& declarator, const BExpr& arg,
                Bindings& bindings) const;
    /// Matches the written type `spec` against `actual`, binding template parameters.
    bool unify(const TemplateInfo& t, const ast::TypeSpec& spec, TypeRef actual, Bindings& bindings) const;
    /// unify() for a parameter written with the alias template `alias`: `Grid<T>`.
    bool unify_alias(const TemplateInfo& alias, const TemplateInfo& t, const ast::TypeSpec& spec, TypeRef actual,
                     Bindings& bindings) const;
    /// "name<int, double>", for messages.
    [[nodiscard]] std::string display(const TemplateInfo& t, const std::vector<TypeRef>& args) const;
    /// Runs `body` with only the template's home scopes and its parameters visible, under
    /// other `names` if it has them; `home`: other scopes, those of a definition apart.
    template <typename Body>
    auto in_template_scope(const TemplateInfo& t, const std::vector<TypeRef>& args, Body body,
                           const std::vector<std::string>& names = {}, const std::vector<Scope*>& home = {});

    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// Every template, by id.
    std::deque<TemplateInfo> templates_;
    /// Class instances -> (template id, arguments).
    std::map<TypeRef, std::pair<std::uint32_t, std::vector<TypeRef>>> origins_;
    /// String literals already placed in static storage, by text.
    std::map<std::string, BVar, std::less<>> literals_;
    int concept_depth_ = 0;  ///< recursion guard
};

}  // namespace cppi::sema
