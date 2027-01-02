#pragma once

/// @file InitializerBinder.hpp
/// @brief Lowers C++ initialization to bound statements: copy- and direct-
/// initialization of scalars, brace lists for arrays and aggregates,
/// constructor calls for classes, and the matching destruction.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/AnalysisContext.hpp"
#include "sema/BoundTree.hpp"

#include "ast/Expr.hpp"
#include "ast/Stmt.hpp"

#include <cppi/SourceRange.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace cppi::sema {

/// Binds initialization and destruction of objects. Functions returning
/// bool return false after reporting an error; statements go to `out`.
class InitializerBinder {
public:
    /// @param ctx The shared analysis state.
    explicit InitializerBinder(AnalysisContext& ctx) noexcept : ctx_(ctx) {}

    /// Initializes the object `target` of `type` as the declarator says.
    /// `fresh_local`: new automatic storage, whose contents start out
    /// indeterminate (globals are zero-initialized beforehand).
    bool initialize(BExprPtr target, TypeRef type, const ast::VarDeclarator& var, bool fresh_local,
                    std::vector<BStmt>& out);

    /// `T x = expr;`
    bool initialize_expr(BExprPtr target, TypeRef type, const ast::Expr& init, std::vector<BStmt>& out);
    /// `T x = {a, b};` / `T x{a, b};`. `first`: the first element, if it is bound already.
    bool initialize_list(BExprPtr target, TypeRef type, const ast::InitList& list, SourceRange range,
                         std::vector<BStmt>& out, BExprPtr first = nullptr);
    /// From an already bound expression (natural category).
    bool initialize_from(BExprPtr target, TypeRef type, BExprPtr value, std::vector<BStmt>& out);
    /// How the program writes that an object begins.
    enum class Written : std::uint8_t {
        Value,    ///< `T(a, b)`; in `T()`, what a constructor written by the compiler doesn't set is 0
        Default,  ///< `T x;`
        Copy      ///< `T x = value;`: not with an explicit constructor
    };
    /// Runs a constructor (or aggregate/default initialization) with `args`.
    bool construct(BExprPtr target, TypeRef type, std::vector<BExprPtr> args, SourceRange range,
                   std::vector<BStmt>& out, Written how = Written::Value);
    /// [dcl.init]: true if `T()` sets everything to 0 before `constructor` runs: the program doesn't write it.
    [[nodiscard]] bool zeroes_first(std::uint32_t constructor) const;
    /// The default initializer of the data member `field` of `object` (`int hp = 100;`).
    bool initialize_default(BExprPtr slot, const BExpr& object, const FieldInfo& field, std::vector<BStmt>& out);
    /// No initializer at all. `complete`: `target` is a complete object (it
    /// gets its headers and its virtual bases), not a base subobject.
    bool default_initialize(BExprPtr target, TypeRef type, bool fresh_local, SourceRange range, std::vector<BStmt>& out,
                            bool complete = true);

    /// Default-initializing an object of `type` runs nothing: no constructor,
    /// no default member initializer, no virtual base to set up.
    [[nodiscard]] bool trivial_default_initialization(TypeRef type) const;

    /// [dcl.init.list]: converting `from` to `to` inside braces narrows (C++11):
    /// floating to integer always, between integer types or from an integer to
    /// a floating type unless `from` is a constant that fits.
    [[nodiscard]] bool narrowing(const BExpr& from, TypeRef to) const;

    /// E if `type` is the standard library's std::initializer_list<E>.
    [[nodiscard]] std::optional<TypeRef> initializer_list_element(TypeRef type) const;
    /// The std::initializer_list<E> type taken by an initializer-list
    /// constructor of `type` (first parameter, any others defaulted), if any.
    [[nodiscard]] std::optional<TypeRef> initializer_list_constructor(TypeRef type) const;
    /// Can every element of `list` become an `element`? If not, `std::vector<std::string> v{3, "x"};`
    /// gives arguments to another constructor.
    [[nodiscard]] bool elements_convert(const ast::InitList& list, TypeRef element) const;

    /// Binds a reference variable: stores the address of the referent in `slot`.
    bool bind_reference(BExprPtr slot, TypeRef reference_type, const ast::Expr& init, std::vector<BStmt>& out);
    /// Makes the member `field` of the object being built, a reference, refer to what `init` gives.
    /// Null if the program does not say: an error.
    bool bind_reference_member(BExprPtr slot, const FieldInfo& field, const ast::Expr* init, SourceRange range,
                               std::vector<BStmt>& out);
    /// The same with a value that is bound already.
    bool bind_reference_to(BExprPtr slot, TypeRef reference_type, BExprPtr value, std::vector<BStmt>& out);

    /// Destroys the object `target`, running destructors (members and bases
    /// are destroyed by the destructor itself).
    void destroy(BExprPtr target, TypeRef type, std::vector<BStmt>& out);
    /// True if destroying an object of `type` runs code (a destructor somewhere).
    [[nodiscard]] bool needs_destruction(TypeRef type) const;

    /// A constructor of a base class, and its arguments.
    struct Inherited {
        /// The constructor.
        std::uint32_t constructor = 0;
        /// What it is given: the parameters of the one that inherits it.
        std::vector<BExprPtr> args;
    };
    /// Runs the constructors of `record`'s bases and members for the
    /// constructor `fn` (its initializer list), then nothing else: the body
    /// follows. `self` is `*this`. `out` ends up as the place for the body: what follows a member that has a
    /// destructor is inside a block that destroys it if an exception passes ([except.ctor]).
    /// @param inherited For a constructor that `using Base::Base;` declares: what it gives to the base's.
    bool construct_members(std::uint32_t record, const ast::FunctionDecl* decl, std::vector<BStmt>*& out,
                           Inherited* inherited = nullptr);
    /// Body of an implicit copy constructor (move constructor, if `move`):
    /// copies (moves) every base and member from `*other` (members run their own).
    bool copy_members(std::uint32_t record, BExprPtr other, bool move, std::vector<BStmt>& out);
    /// Body of an implicit operator=: assigns every base and member, moving
    /// them if `move` (headers stay: the object keeps its dynamic type).
    bool assign_members(std::uint32_t record, BExprPtr other, bool move, std::vector<BStmt>& out);

    /// Destroys `record`'s members and bases, in reverse order (end of a destructor).
    void destroy_members(std::uint32_t record, std::vector<BStmt>& out);

    /// True for a class that a list gives its bases and fields to, without a constructor.
    [[nodiscard]] bool is_aggregate(TypeRef type) const;

private:
    /// What an implicit member does with each member of the class.
    struct Transfer {
        bool assign = false;  ///< to an object that exists (operator=), not a new one
        bool move = false;    ///< from an object about to go: its moves, if it has them
    };
    /// Copies or moves `source` into `target`, both of `type`: element by
    /// element for arrays, as plain cells when nothing has to run.
    bool transfer(BExprPtr target, BExprPtr source, TypeRef type, Transfer how, std::vector<BStmt>& out);
    /// Matches designated initializers `{.x = 5}` to the fields of aggregate `type`
    /// (`given[i]` is field i's initializer, or null); false after reporting.
    bool designate(TypeRef type, const ast::InitList& list, std::vector<const ast::Expr*>& given);
    /// One element of a braced list into a scalar `type` (narrowing is an error, C++11).
    /// `bound`: `item`, if it is bound already.
    bool initialize_element(BExprPtr target, TypeRef type, const ast::Expr& item, std::vector<BStmt>& out,
                            BExprPtr bound = nullptr);
    /// `{1, 2}` for an aggregate: a value for each base (C++17) and each field, in order, or for the
    /// fields that it names. `first`: the first value, if it is bound already.
    bool initialize_members(const BExpr& target, TypeRef type, const ast::InitList& list, SourceRange range,
                            std::vector<BStmt>& out, BExprPtr first);
    /// `type` is std::initializer_list<element_type>: the elements go into a
    /// temporary array and `target` points at it.
    bool initialize_initializer_list(BExprPtr target, TypeRef type, TypeRef element_type, const ast::InitList& list,
                                     SourceRange range, std::vector<BStmt>& out);
    /// Initializes the virtual bases of a complete object of `record`.
    bool init_virtual_bases(const BExpr& target, std::uint32_t record, SourceRange range, std::vector<BStmt>& out);
    /// Runs a constructor of a base class on a base subobject (no headers).
    /// @param only The constructor, if it is known already: else the arguments choose one.
    bool construct_base(BExprPtr target, std::uint32_t base_record, std::vector<BExprPtr> args, SourceRange range,
                        std::vector<BStmt>& out, std::optional<std::uint32_t> only = std::nullopt);

    /// A bound statement holding `node`.
    static BStmt stmt(SourceRange range, auto node) {
        BStmt s;
        s.range = range;
        s.node.emplace<decltype(node)>(std::move(node));  // an assignment would build another variant first
        return s;
    }
    /// Element `index` of an array lvalue.
    [[nodiscard]] BExprPtr element(const BExpr& array, std::uint32_t index) const;
    /// A field of a record lvalue.
    [[nodiscard]] BExprPtr field_of(const BExpr& record, const FieldInfo& field) const;
    /// A base subobject of a record lvalue.
    [[nodiscard]] BExprPtr base_of(const BExpr& record, const BaseInfo& base) const;

    /// The shared analysis state.
    AnalysisContext& ctx_;
};

}  // namespace cppi::sema
