#pragma once

/// @file ExpressionBinder.hpp
/// @brief Binds AST expressions: resolves names, checks types, makes every
/// implicit conversion explicit and decides what is an object (lvalue) and what
/// is a value (rvalue).
///
/// A Visitor over ast::Expr.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/AnalysisContext.hpp"
#include "sema/BoundTree.hpp"
#include "sema/ConstEvaluator.hpp"
#include "sema/MemberLookup.hpp"
#include "sema/Symbol.hpp"
#include "sema/TypeResolver.hpp"

#include "ast/Expr.hpp"

#include <bit>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace cppi::sema {

/// Binds expressions: from AST expressions to typed, explicit bound expressions.
/// Functions returning BExprPtr return null after reporting an error.
class ExpressionBinder {
public:
    /// Where the expression appears: a function named as a whole statement
    /// (`harvest;`) is only a warning, but as a value it is an error.
    enum class Use : std::uint8_t { Statement, Value };

    /// @param ctx The shared analysis state.
    explicit ExpressionBinder(AnalysisContext& ctx) noexcept : ctx_(ctx), members_(ctx.types, ctx.hierarchy) {}

    /// The expression in its natural category (lvalue or rvalue), or null
    /// after reporting why it is invalid.
    [[nodiscard]] BExprPtr bind(const ast::Expr& expr, Use use = Use::Value);
    /// Scalars are loaded and arrays decay; records stay lvalues.
    [[nodiscard]] BExprPtr bind_rvalue(const ast::Expr& expr);
    /// An rvalue converted to `to`, reporting cannot-convert otherwise.
    [[nodiscard]] BExprPtr bind_converted(const ast::Expr& expr, TypeRef to);
    /// A condition (if, while, &&...): converted to bool.
    [[nodiscard]] BExprPtr bind_condition(const ast::Expr& expr);

    /// The operand of `sizeof` or `decltype`: nothing of it is run.
    BExprPtr bind_unevaluated(const ast::Expr& expr);
    /// The type that `decltype(expr)` names, or nullopt after reporting why it is invalid.
    std::optional<ResolvedType> decltype_of(const ast::Expr& expr);
    /// True for the object that a call or `T(...)` makes: it ends with the expression.
    [[nodiscard]] static bool makes_object(const BExpr& expr);
    /// A parameter that is never given a value: `requires (T a) { a + a; }`, `auto f(T a) -> decltype(a + a)`.
    void declare_parameter(const std::string& name, const ResolvedType& type);
    /// `expr` as an rvalue: scalars are loaded, arrays decay to pointers.
    [[nodiscard]] BExprPtr to_rvalue(BExprPtr expr);
    /// `rvalue` implicitly converted to `to` (through a conversion operator for
    /// classes), reporting cannot-convert otherwise.
    [[nodiscard]] BExprPtr convert_to(BExprPtr rvalue, TypeRef to);
    /// `expr` converted to bool for a condition (explicit operator bool allowed).
    [[nodiscard]] BExprPtr to_condition(BExprPtr expr);
    /// A class operand of a built-in operator through its conversion operator.
    [[nodiscard]] BExprPtr to_number(BExprPtr expr);
    /// Calls the conversion operator `function` on `object`.
    [[nodiscard]] BExprPtr call_conversion(BExprPtr object, std::uint32_t function);

    /// `object` turned into a `to` by its conversion operator, if that is how a class becomes
    /// one; otherwise `object` as it is (the right type already, or a constructor's argument).
    [[nodiscard]] BExprPtr convert_object(BExprPtr object, TypeRef to);
    /// What a callee receives for a parameter of type `param`.
    [[nodiscard]] BExprPtr as_argument(BExprPtr arg, TypeRef param);

    /// The object that `pointer`, the cell of a member that is a reference, points to.
    [[nodiscard]] BExprPtr referred(BExprPtr pointer) const;

    /// A temporary in the current frame holding the scalar `value`.
    [[nodiscard]] BExprPtr materialize(BExprPtr value);

    /// An object of class `type`: a temporary. If the expression being bound is what names it, as
    /// `Cow(3)` does, it can be the result of the function: see bind_result. `build` constructs it
    /// in the lvalue that it gets.
    [[nodiscard]] BExprPtr create_object(TypeRef type, SourceRange range, bool named,
                                         const std::function<bool(BExprPtr target, std::vector<BStmt>& out)>& build);

    /// `this` inside a member function (a pointer rvalue), or null.
    [[nodiscard]] BExprPtr this_pointer(SourceRange range);
    /// The object `*this`.
    [[nodiscard]] BExprPtr this_object(SourceRange range);

    /// The `base` subobject of the record lvalue `object`.
    [[nodiscard]] BExprPtr base_subobject(BExprPtr object, std::uint32_t base_record);

    /// Calls a resolved function with prepared arguments.
    [[nodiscard]] BExprPtr make_call(const Callee& callee, std::vector<BExprPtr> args, SourceRange range,
                                     std::optional<std::uint32_t> virtual_slot = std::nullopt);

    /// Member lookup, shared with the other binders.
    [[nodiscard]] MemberLookup& members() noexcept { return members_; }
    /// The access of the member function `function`, which an object of class `found_in` has, and the class
    /// that gives it: the one that declares it or, with `using Base::grow;`, `found_in`.
    [[nodiscard]] std::pair<ast::Access, std::uint32_t> access_of(std::uint32_t function, std::uint32_t found_in) const;
    /// True if the code being bound can use a member of class `owner` declared with `access`.
    [[nodiscard]] bool may_use(ast::Access access, std::uint32_t owner) const {
        if (ctx_.fn == nullptr) {
            return members_.accessible(access, owner, std::nullopt);
        }
        return members_.accessible(access, owner, ctx_.class_around(), ctx_.functions[ctx_.fn->function].friend_of);
    }

    /// Whether `name`, alone in the function being bound, is a data member or a member function:
    /// of its class, of its bases or, in a lambda, of what it captured.
    [[nodiscard]] bool names_member(const std::string& name) const;

    /// `object.name(args)`, reporting if there is no such member function.
    [[nodiscard]] BExprPtr call_method(BExprPtr object, const std::string& name, std::vector<BExprPtr> args,
                                       SourceRange range) {
        return call_candidates(name, {}, std::move(args), range, range, std::move(object), true);
    }

    /// `object.begin()` or, if its class has no such member, `begin(object)`, a function of the
    /// namespace of the class: how `for (x : object)` gets where it starts and ends.
    [[nodiscard]] BExprPtr range_limit(BExprPtr object, const std::string& name, SourceRange range);

    /// Calls `name`: one of `candidates` or, with an `object`, one of its
    /// member functions (dispatched virtually if `dynamic`) or one of the
    /// `member_templates` instances. `templates_only`: `obj.f<int>()`.
    BExprPtr call_candidates(const std::string& name, const std::vector<Callee>& candidates, std::vector<BExprPtr> args,
                             SourceRange range, SourceRange callee_range, BExprPtr object, bool dynamic,
                             const std::vector<Callee>& member_templates = {}, bool templates_only = false);

    /// What `expr` gives, for a function that returns a `type`. If it is an object that it creates,
    /// as `Cow(3)` or a call to another function, that is the result itself, `result()`: nothing is
    /// copied. `in_place` says so.
    BExprPtr bind_result(const ast::Expr& expr, TypeRef type, const std::function<BExprPtr()>& result, bool& in_place);

    /// `new T{a, b}` for a class whose members or list take the values.
    BExprPtr new_from_list(BNew node, const ast::InitList& list, TypeRef type, bool is_const, SourceRange range);
    /// `new T(source)` for a class copied cell by cell.
    BExprPtr heap_copy(BNew node, BExprPtr source, TypeRef type, bool is_const, SourceRange range);
    /// `requires (T a) { a + a; }`: a compile-time bool.
    BExprPtr requires_expr(const ast::RequiresExpr& r, SourceRange range);
    /// Does `record` have a call operator (possibly a template: generic lambdas)?
    [[nodiscard]] bool is_function_object(std::uint32_t record) const;
    /// `f(args)` on a function object.
    BExprPtr call_function_object(BExprPtr object, std::vector<BExprPtr> args, SourceRange range,
                                  SourceRange callee_range);
    /// Calls a value: a pointer to a function or a function object. `invoked`: as std::invoke
    /// does, so also `&Class::function`, which takes the object as its first argument.
    BExprPtr call_value(BExprPtr callee, std::span<const ast::Expr> written, SourceRange range,
                        SourceRange callee_range, bool invoked);

    /// `T(args)`: a temporary of a class, a number converted to `T`, or zero without arguments.
    [[nodiscard]] BExprPtr functional_cast(TypeRef type, std::vector<BExprPtr> args, SourceRange range);
    /// `Point(1, 2)`: a temporary object built by a constructor.
    [[nodiscard]] BExprPtr construct_temporary(TypeRef type, std::vector<BExprPtr> args, SourceRange range,
                                               bool named = false);
    /// A temporary of `type` list-initialized from `list` (an argument
    /// `{5, 2}`, `v = {4, 5}`, `for (int x : {1, 2})`).
    [[nodiscard]] BExprPtr list_temporary(TypeRef type, const ast::InitList& list, SourceRange range,
                                          bool named = false);

    /// A pointer to free function `function` (its id + 1), as `twice` or `&twice`.
    BExprPtr function_pointer(std::uint32_t function, SourceRange range);
    /// The value of `call`, to a function that returns `type`: what a reference refers to, and an object in a
    /// temporary.
    BExprPtr returned(BCall call, TypeRef type, SourceRange range);
    /// A call through the function pointer `target`.
    BExprPtr indirect_call(BExprPtr target, std::vector<BExprPtr> args, SourceRange range);
    /// `std::get<I>(t)` on a std::tuple or std::pair: element I; null if `c` is not that.
    BExprPtr tuple_get(const ast::CallExpr& c, std::vector<BExprPtr>& args, SourceRange range);
    /// Inside a lambda that captured `this` ([this], [*this] or a default
    /// capture in a member function): the enclosing object's address; else null.
    BExprPtr captured_this(SourceRange range);
    /// `a <=> b` (C++20).
    BExprPtr three_way(BExprPtr lhs, BExprPtr rhs, SourceRange range);

    /// `__cppi_allocate<T>(n)` (prelude only): storage for `n` objects of
    /// `type`, not constructed, tracked like `new T[n]` (leaks, double frees).
    [[nodiscard]] BExprPtr allocate(TypeRef type, BExprPtr count, SourceRange range);
    /// `__cppi_deallocate(p)` (prelude only): frees storage from allocate()
    /// without running destructors.
    [[nodiscard]] BExprPtr deallocate(BExprPtr pointer, SourceRange range);
    /// `__cppi_thread_start(entry, task)` (prelude only): a new thread runs `entry(task)`.
    [[nodiscard]] BExprPtr start_thread(const ast::CallExpr& c, SourceRange range);

    // Small node builders shared with the other binders.
    /// A bound expression of `type` holding `node`.
    [[nodiscard]] static BExprPtr make(TypeRef type, bool lvalue, SourceRange range, auto node) {
        auto e = std::make_unique<BExpr>();
        e->type = type;
        e->lvalue = lvalue;
        e->range = range;
        e->node.emplace<decltype(node)>(std::move(node));  // an assignment would build another variant first
        return e;
    }
    /// A constant of `type` with the given bits.
    [[nodiscard]] static BExprPtr constant(TypeRef type, std::int64_t bits, SourceRange range) {
        return make(type, false, range, BConst{bits});
    }
    /// The constant of `type` whose value is `value`.
    [[nodiscard]] static BExprPtr constant(TypeRef type, const ConstEvaluator::Value& value, SourceRange range) {
        return constant(type, value.is_double ? std::bit_cast<std::int64_t>(value.d) : value.i, range);
    }
    /// The static data member or the constant of a class that `member` is.
    [[nodiscard]] BExprPtr static_value(const Symbol& member, const std::string& name, SourceRange range) const;
    /// What `name` is where the program is now. Of a name that nobody declares, the function of C.
    [[nodiscard]] Symbol* find(const std::string& name) const;
    /// The variable `symbol` names, checking access to static data members.
    [[nodiscard]] BExprPtr variable(const Symbol& symbol, const std::string& name, SourceRange range) const;
    /// The frame slot of the object that `expr` creates: whoever receives it can keep it there.
    /// @return nullopt if `expr` creates none, or if it is a value.
    [[nodiscard]] static std::optional<std::uint32_t> object_slot(const BExpr& expr);
    /// A static data member of `record` (or of a base), or nullptr.
    [[nodiscard]] Symbol* static_member(std::uint32_t record, std::string_view name) const;

private:
    /// Binds `expr` by node type (the work behind bind()).
    BExprPtr bind_node(const ast::Expr& expr, Use use);
    /// An expression without operands (a literal, a name, `this`): out of bind_node(), which nests.
    BExprPtr bind_leaf(const ast::Expr& expr, Use use);

    /// An integer literal, typed as the standard says (`int`, `long`, unsigned...).
    BExprPtr int_literal(const ast::IntLiteral& lit, SourceRange range);
    /// A name: a variable, constant, function or member.
    BExprPtr identifier(const ast::Identifier& id, SourceRange range, Use use);
    /// The expression a found symbol stands for.
    BExprPtr from_symbol(Symbol& found, const std::string& name, SourceRange range, Use use);
    /// A call expression: free function, host function, constructor, function object...
    BExprPtr call(const ast::CallExpr& call, SourceRange range);
    /// A call to the member template that `c` names, of the class `record`.
    BExprPtr call_member_template(const ast::CallExpr& c, std::uint32_t record, SourceRange range);
    /// `object.f(args)` / `pointer->f(args)`.
    BExprPtr method_call(const ast::CallExpr& call, const ast::MemberExpr& callee, SourceRange range);
    /// A unary operator (built-in or overloaded).
    BExprPtr unary(const ast::UnaryExpr& u, SourceRange range);
    /// Calls a member function; the object, or a pointer to it, is the first argument.
    BExprPtr call_member(std::uint32_t function, std::vector<BExprPtr> args, SourceRange range);
    /// Calls the member function `callee`, already chosen, on `object`. `dynamic`: as a virtual one if it is.
    BExprPtr call_on(BExprPtr object, const Callee& callee, std::vector<BExprPtr> args, SourceRange range,
                     bool dynamic);
    /// What a pointer points to: `*pointer`.
    [[nodiscard]] BExprPtr pointee(BExprPtr pointer, SourceRange range) const;
    /// A static member function as a value, alone in `functions`: a pointer to it, as for any other function.
    /// @return nullopt if it is another kind of member function, or there are several.
    std::optional<BExprPtr> static_function(const std::vector<std::uint32_t>& functions, SourceRange range);
    /// `&Class::name`, for a member that is not static.
    /// @return nullopt if `id` names anything else; null if it does but cannot be used.
    std::optional<BExprPtr> member_pointer(const ast::Identifier& id, SourceRange range);
    /// A binary operator (built-in or overloaded).
    BExprPtr binary(const ast::BinaryExpr& b, SourceRange range);
    /// A built-in arithmetic, comparison or pointer operator, after the usual
    /// arithmetic conversions.
    BExprPtr arithmetic(ast::BinaryOp op, BExprPtr lhs, BExprPtr rhs, SourceRange range);
    /// `=` and compound assignments.
    BExprPtr assign(const ast::AssignExpr& a, SourceRange range);
    /// `++` and `--`.
    BExprPtr inc_dec(const ast::IncDecExpr& e, SourceRange range);
    /// `?:`.
    BExprPtr conditional(const ast::ConditionalExpr& c, SourceRange range);
    /// `a[i]` (built-in or operator[]).
    BExprPtr subscript(const ast::SubscriptExpr& s, SourceRange range);
    /// C++23 `obj[i, j]`.
    BExprPtr multidimensional_subscript(const ast::SubscriptExpr& s, BExprPtr base, SourceRange range);
    /// `object.member` / `pointer->member`.
    BExprPtr member(const ast::MemberExpr& m, SourceRange range);
    /// E0304 when `member` of the library class `type` is newer than the standard in use.
    void check_library_member(TypeRef type, const std::string& member, SourceRange range);
    /// Member `name` of the record lvalue `object` (`want_methods`: a member
    /// function may be named, for a call).
    BExprPtr member_of(BExprPtr object, const std::string& name, SourceRange name_range, SourceRange range,
                       bool want_methods);
    /// C-style, functional and static_cast conversions.
    BExprPtr cast(const ast::CastExpr& c, SourceRange range);
    /// For `p->x` on a class: applies its operator-> until a pointer results.
    BExprPtr through_arrow(BExprPtr base, SourceRange range);
    /// The class that an expression like `Point` or `Box<int>` names, or nullopt if it is no class; the
    /// inner nullopt: it is one, but not valid (already reported).
    [[nodiscard]] std::optional<std::optional<TypeRef>> named_class(const ast::Expr& expr) const;
    /// `static_cast<type>(object)` for a reference: the same object, as its class, a base or a class
    /// derived from it. Nullptr, with `object` as it was, for any other type: it is converted.
    BExprPtr cast_to_reference(BExprPtr& object, TypeRef type, SourceRange range);
    /// `const_cast<type>(expr)`: the same object, which can be changed or not as `type` says.
    BExprPtr const_cast_to(TypeRef type, const ast::Expr& expr, SourceRange range);
    /// `dynamic_cast<type>(expr)`: null, or std::bad_cast for a reference, if the object is not of that class.
    BExprPtr dynamic_cast_to(TypeRef type, const ast::Expr& expr, SourceRange range);
    /// `sizeof`.
    BExprPtr size_of(const ast::SizeofExpr& s, SourceRange range);
    /// The type of the data member that `desc`, which reads like a type, names: `Point::x`.
    std::optional<TypeRef> named_member(const ast::TypeDesc& desc);
    /// `new`.
    BExprPtr new_expr(const ast::NewExpr& n, SourceRange range);
    /// `delete` / `delete[]`.
    BExprPtr delete_expr(const ast::DeleteExpr& d, SourceRange range);
    /// A lambda: its closure class and the object initialized with the captures.
    BExprPtr lambda(const ast::LambdaExpr& l, SourceRange range);

    /// Overloaded operators: is there a user-declared `name` (e.g. "operator+")
    /// for these operand types? Then calls it.
    [[nodiscard]] bool has_operator(const std::string& name, const BExpr& lhs, const BExpr* rhs);
    /// The operators that the class of a left operand has as members.
    struct MemberOperators {
        bool found = false;                          ///< some take that many operands, whatever their types
        ConversionRank best = ConversionRank::None;  ///< the best conversion of the right operand
        std::vector<Callee> instances;               ///< the ones that come from templates
    };
    /// The member operators called `name` for these operands (`rhs` is null for a unary one).
    [[nodiscard]] MemberOperators member_operators(const std::string& name, const BExpr& lhs, const BExpr* rhs);
    /// Argument-dependent lookup: adds to `out` the functions called `name` of the namespaces that the classes
    /// of `args` belong to, and the friends of those classes ([basic.lookup.argdep]).
    void add_associated(const std::string& name, const std::vector<const BExpr*>& args, SourceRange range,
                        std::vector<Callee>& out);
    /// Adds to `out` the functions and the instances for `args` of the function templates that `symbol` names.
    void add_functions(const Symbol* symbol, const std::vector<const BExpr*>& args, SourceRange range,
                       std::vector<Callee>& out) const;
    /// Non-member operator functions named `name` that could take these operands.
    [[nodiscard]] std::vector<Callee> free_operators(const std::string& name, const BExpr& lhs, const BExpr* rhs);
    /// Calls the overloaded operator `name` with one or two operands.
    BExprPtr call_operator(const std::string& name, BExprPtr lhs, BExprPtr rhs, SourceRange range);

    /// Must be a modifiable lvalue; reports otherwise.
    bool check_modifiable(const BExpr& target, const ast::Expr& source);
    /// Reports that `op` cannot take these operands (no-operator for classes).
    void report_invalid_operands(std::string_view op, const BExpr& lhs, const BExpr* rhs, SourceRange range);
    /// Every visible variable and constant name, for "did you mean" suggestions.
    [[nodiscard]] std::vector<std::string> value_names() const;

    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// Finds members of classes.
    MemberLookup members_;
    /// The expression being bound, the innermost one.
    const ast::Expr* current_ = nullptr;
    /// Where to create the object that an expression makes, if it makes a `type`: see bind_result.
    struct Place {
        const ast::Expr* expr = nullptr;
        TypeRef type = TypeTable::kVoid;
        const std::function<BExprPtr()>* target = nullptr;
        bool used = false;
    };
    Place place_;
};

}  // namespace cppi::sema
