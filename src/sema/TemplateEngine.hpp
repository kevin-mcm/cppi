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
#include "sema/PackExpander.hpp"
#include "sema/TemplateInfo.hpp"

#include "ast/Expr.hpp"
#include "ast/Stmt.hpp"

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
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
    /// `Box(const char*) -> Box<std::string>;` (C++17): `guide` is the FunctionDef, `params` its
    /// template's parameters, if it has them.
    bool declare_guide(const ast::Stmt& guide, const std::vector<ast::TemplateParam>& params, SourceRange range);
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
    /// True if the function template of the instance `a` is for less than the one of `b`, which takes all
    /// that it takes: `f(T*)` against `f(T)` ([temp.func.order]).
    [[nodiscard]] bool more_specialized(std::uint32_t a, std::uint32_t b);
    /// "text": an array of chars in static storage.
    [[nodiscard]] BExprPtr string_literal(const ast::StringLiteral& literal, SourceRange range);

    // --- C++20 concepts -------------------------------------------------------
    /// What `name<...>` is without parentheses: `Number<int>`, true or false; `pi<double>`, the instance
    /// of a variable template; `twice<int>`, a function.
    [[nodiscard]] BExprPtr named_value(const ast::CallExpr& id, SourceRange range);
    /// Does `first` (followed by `spec`'s own template arguments) satisfy the
    /// concept named by `spec`? `{ e } -> std::convertible_to<T>` asks this.
    [[nodiscard]] std::optional<bool> concept_holds(const ast::TypeSpec& spec, TypeRef first, SourceRange range);
    /// Binds `expr` as a condition without reporting anything: true only if it
    /// is valid and constantly true.
    [[nodiscard]] bool holds(const ast::Expr& expr);

    /// `__cppi_is_same<A, B>()`, `__cppi_is_integral<T>()`...: the answer, or nullopt if `name` is not one.
    [[nodiscard]] std::optional<bool> type_trait(const std::string& name, const std::vector<TypeRef>& args) const;

    /// The class template and arguments `type` was instantiated from.
    [[nodiscard]] std::optional<std::pair<std::uint32_t, std::vector<TypeRef>>> origin(TypeRef type) const;
    /// Template `id`.
    [[nodiscard]] const TemplateInfo& info(std::uint32_t id) const { return templates_[id]; }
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
        std::uint32_t template_id = 0;  ///< the template (for a member of a class template, the class)
        std::vector<TypeRef> args;      ///< its arguments
        std::optional<TypeRef> type;    ///< the class instance, for its members
        std::string library_entry;      ///< its name in notes, if it is the library's ("std::sort<P>")
        /// Its names for the parameters, if it was defined outside the class.
        std::vector<std::string> names = {};  // NOLINT(readability-redundant-member-init): most of them leave it out
        /// What is visible there, if that is not where the template is declared.
        std::vector<Scope*> home = {};  // NOLINT(readability-redundant-member-init): most of them leave it out
    };
    /// The template that is used for some arguments: the one they name, or a specialization of it, which
    /// has its own parameters.
    struct Source {
        std::uint32_t id = 0;       ///< the template
        std::vector<TypeRef> args;  ///< its arguments
    };
    /// Gives `t` its parameters.
    static void set_parameters(TemplateInfo& t, const std::vector<ast::TemplateParam>& params);
    /// The declaration of the function template `t`.
    [[nodiscard]] static const ast::FunctionDecl& function_decl(const TemplateInfo& t);
    /// Is `t` a function template?
    [[nodiscard]] static bool is_function(const TemplateInfo& t) {
        return !t.is_class && !t.is_concept && t.alias == nullptr && t.variable == nullptr;
    }
    /// Reports the packs that `t` does not expand, or expands without need, whether it is used or not.
    bool check_packs(const TemplateInfo& t);
    /// The function template of `symbol` declared with `signature`, if there is one.
    [[nodiscard]] std::optional<std::uint32_t> find_function(const Symbol* symbol, const std::string& signature) const;
    /// Another declaration of the function template `id`: its definition, or the same again.
    bool declare_again(std::uint32_t id, const ast::TemplateDecl& decl, SourceRange range);
    /// Leaves the body of the instance `function` of the function template `id` for its first use; `decl`
    /// is the declaration that the instance has.
    void defer_instance(std::uint32_t id, const std::vector<TypeRef>& args, std::uint32_t function,
                        const ast::FunctionDecl* decl);
    /// The instance of a class template that `name<descs...>` names: the template and the arguments written.
    [[nodiscard]] std::optional<Source> named_instance(Symbol* symbol, const std::vector<ast::TypeDesc>& descs,
                                                       const std::string& name, SourceRange range);

    // --- Specializations (TemplateSpecializations.cpp) ------------------------
    /// `template <> class Box<bool> { ... };`, `template <class T> class Box<T*> { ... };`, or one of a
    /// variable template: `pattern` is what it is written for.
    bool specialize(Symbol* symbol, const ast::TemplateDecl& decl, const std::vector<ast::TypeDesc>& pattern,
                    const std::string& name, SourceRange range);
    /// `template <> void show<int>(int x) { ... }`.
    bool specialize_function(const ast::FunctionDecl& fn, SourceRange range);
    /// `template <> void Box<int>::show() { ... }`, `template <> int Counter<int>::count = 5;`.
    bool specialize_member(const ast::TemplateDecl& decl, const ast::TypeSpec& owner);
    /// What is used for the arguments `args` of template `id`; nullopt, reported, if two
    /// specializations are as good.
    [[nodiscard]] std::optional<Source> choose(std::uint32_t id, const std::vector<TypeRef>& args, SourceRange range);
    /// The arguments of the specialization `id` if it is for `args`; `constraints`: does it have to meet them?
    [[nodiscard]] std::optional<std::vector<TypeRef>> match(std::uint32_t id, const std::vector<TypeRef>& args,
                                                            bool constraints);
    /// What the specialization `id` is written for, with its own arguments `own`: those of its template.
    [[nodiscard]] std::optional<std::vector<TypeRef>> pattern_args(std::uint32_t id, const std::vector<TypeRef>& own);
    /// Arguments for template `id` that no program has: what fits them, fits any.
    [[nodiscard]] const std::vector<TypeRef>& invented(std::uint32_t id);
    /// Is the specialization `a` for less than `b`, which is for all that `a` is for?
    [[nodiscard]] bool narrower(std::uint32_t a, std::uint32_t b);
    /// more_specialized() for two templates.
    [[nodiscard]] bool template_more_specialized(std::uint32_t a, std::uint32_t b);
    /// Does the function template `id` take the parameters of `other`, whatever its arguments?
    [[nodiscard]] bool accepts(std::uint32_t id, std::uint32_t other);
    /// The types of the parameters of the function template `t` with `args`.
    [[nodiscard]] std::optional<std::vector<TypeRef>> parameter_types(const TemplateInfo& t,
                                                                      const std::vector<TypeRef>& args);
    /// True if `t` has constraints.
    [[nodiscard]] static bool is_constrained(const TemplateInfo& t) {
        return !t.constrained.empty() || !t.requirements.empty();
    }
    /// The template that `template <class T> T Box<T*>::get() { ... }` defines a member of: the class
    /// template `id`, or its specialization for `owner`.
    [[nodiscard]] std::optional<std::uint32_t> owner_template(std::uint32_t id, const ast::TemplateDecl& decl,
                                                              const ast::TypeSpec& owner);
    /// The instance of variable template `id` for `args` (made on first use).
    [[nodiscard]] const Symbol* instantiate_variable(std::uint32_t id, const std::vector<TypeRef>& args,
                                                     SourceRange range);
    /// The class that the guides of `id` say for `args`.
    [[nodiscard]] std::optional<TypeRef> guided(std::uint32_t id, const std::vector<const BExpr*>& args);
    /// What an aggregate without constructors is made from: its bases and its members, as parameters.
    [[nodiscard]] static std::vector<ast::Param> aggregate_members(const ast::RecordDef& def);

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
    /// `args` without the last ones that are the defaults of `t`: `std::set<int>` is clearer than
    /// `std::set<int, std::less<int>>`.
    [[nodiscard]] std::vector<TypeRef> without_defaults(const TemplateInfo& t, std::vector<TypeRef> args);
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

    /// The type of the non-type parameter `index` of `t`, or null if it is a type.
    [[nodiscard]] static const ast::TypeSpec* value_type(const TemplateInfo& t, std::size_t index) {
        return index < t.value_types.size() ? t.value_types[index] : nullptr;
    }
    /// The template argument `desc` for parameter `index` of `t`, after the arguments `previous`: a type,
    /// or for a non-type parameter a template_value() of the constant it denotes.
    [[nodiscard]] std::optional<TypeRef> template_arg(const TemplateInfo& t, std::size_t index,
                                                      const ast::TypeDesc& desc, const std::vector<TypeRef>& previous);
    /// `value`, of type `type`, as the non-type parameter `index` of `t` has it.
    [[nodiscard]] std::optional<TypeRef> typed_value(const TemplateInfo& t, std::size_t index, TypeRef type,
                                                     std::int64_t value, const std::vector<TypeRef>& previous);
    /// The arguments written for `t`, one after another, those of its pack too. `first`: others before them.
    [[nodiscard]] std::optional<std::vector<TypeRef>> written_args(const TemplateInfo& t,
                                                                   const std::vector<ast::TypeDesc>& descs,
                                                                   std::vector<TypeRef> first = {});
    /// written_args() for one of several templates: nullopt, without an error, if they are not for it.
    [[nodiscard]] std::optional<std::vector<TypeRef>> explicit_args(const TemplateInfo& t,
                                                                    const std::vector<ast::TypeDesc>& descs,
                                                                    bool others);
    /// One argument for each parameter of `t`: a pack takes the rest of `written`, and the defaults
    /// complete them. nullopt if they are too many or too few. `range`: where the program names `t`.
    [[nodiscard]] std::optional<std::vector<TypeRef>> complete_args(const TemplateInfo& t, std::vector<TypeRef> written,
                                                                    SourceRange range);
    /// One argument for each parameter of `t`, from what was found. nullopt if one is missing.
    [[nodiscard]] std::optional<std::vector<TypeRef>> collect(const TemplateInfo& t,
                                                              const std::map<std::string, TypeRef, std::less<>>& found);
    /// What the name of a parameter means with the argument `arg`.
    [[nodiscard]] Symbol argument_symbol(TypeRef arg) const;
    /// `node` as the instance of `t` with `args` has it: itself, or if the template has packs a copy
    /// without them. Null after reporting that they cannot be expanded. `names`: as in in_template_scope().
    template <class Node>
    [[nodiscard]] const Node* expanded(const TemplateInfo& t, const std::vector<TypeRef>& args, const Node& node,
                                       const std::vector<std::string>& names = {});
    /// The function that `instantiate` makes, for a call that can choose it. With `others` to choose,
    /// one whose signature makes no sense for the arguments is left aside in silence.
    template <class F>
    std::optional<std::uint32_t> as_candidate(bool others, F instantiate);
    /// The instance of function template `id` for `args` (made on first use).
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
    /// `twice<int>`: the address of the function that the arguments written name.
    [[nodiscard]] BExprPtr function_value(const Symbol& symbol, const ast::CallExpr& id, SourceRange range);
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
    /// The default of the template parameter after `previous` (`class U = int`), for a program that names `t` at
    /// `range`.
    [[nodiscard]] std::optional<TypeRef> default_arg(const TemplateInfo& t, const std::vector<TypeRef>& previous,
                                                     SourceRange range);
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
    /// The copies that expanded() makes: instances point to them.
    std::vector<std::shared_ptr<const void>> copies_;
    int concept_depth_ = 0;  ///< recursion guard
};

template <typename Body>
auto TemplateEngine::in_template_scope(const TemplateInfo& t, const std::vector<TypeRef>& args, Body body,
                                       const std::vector<std::string>& names, const std::vector<Scope*>& home) {
    auto previous = ctx_.symbols.isolate(home.empty() ? t.home : home);
    ctx_.symbols.push(Scope::Kind::Block);
    Scope& scope = ctx_.symbols.current();
    for (std::size_t i = 0; i < t.params.size() && i < args.size(); ++i) {
        const std::string& name = i < names.size() ? names[i] : t.params[i];
        if (!ctx_.types.is_pack(args[i])) {
            scope.add(name, argument_symbol(args[i]));
            continue;
        }
        const std::vector<TypeRef>& elements = ctx_.types.pack_elements(args[i]);
        for (std::size_t k = 0; k < elements.size(); ++k) {
            scope.add(PackExpander::element(name, k), argument_symbol(elements[k]));
        }
        Symbol whole;  // without `...`, which is reported already
        whole.kind = SymbolKind::Poisoned;
        scope.add(name, whole);
    }
    auto result = body();
    ctx_.symbols.pop();
    ctx_.symbols.restore(std::move(previous));
    return result;
}

template <class Node>
const Node* TemplateEngine::expanded(const TemplateInfo& t, const std::vector<TypeRef>& args, const Node& node,
                                     const std::vector<std::string>& names) {
    if (!t.variadic()) {
        return &node;
    }
    PackExpander::Sizes sizes;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (t.packs[i]) {
            sizes[i < names.size() ? names[i] : t.params[i]] = ctx_.types.pack_elements(args[i]).size();
        }
    }
    auto copy = std::make_shared<Node>(node);
    const std::size_t errors = ctx_.sink.errors();
    PackExpander(ctx_, sizes).expand(*copy);
    if (ctx_.sink.errors() != errors) {
        return nullptr;
    }
    const Node* const out = copy.get();
    copies_.push_back(std::move(copy));
    return out;
}

}  // namespace cppi::sema
