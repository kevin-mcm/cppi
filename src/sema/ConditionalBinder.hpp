#pragma once

/// @file ConditionalBinder.hpp
/// @brief Binds `c ? a : b` ([expr.cond]).
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "ast/Expr.hpp"
#include "sema/AnalysisContext.hpp"
#include "sema/BoundTree.hpp"
#include "sema/OptionalPart.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>

namespace cppi::sema {

/// `c ? a : b` is one of the two objects that it names, or a value, or an object that both sides
/// create in the same place: only one of them runs, so nothing has to be copied.
class ConditionalBinder {
public:
    /// @param ctx    The shared analysis state.
    /// @param range  Where the expression is written.
    /// @param type   The class that whoever receives the value wants, and
    /// @param object where it has to be created, if the expression creates one; empty: nobody said so.
    ConditionalBinder(AnalysisContext& ctx, SourceRange range, TypeRef type, std::function<BExprPtr()> object);

    /// @return null if it is not valid; it was reported.
    BExprPtr bind(const ast::ConditionalExpr& c);
    /// The object was created where the constructor was told.
    [[nodiscard]] bool in_place() const noexcept { return in_place_; }

private:
    /// `a` or `b`.
    struct Side {
        explicit Side(FunctionContext* fn) noexcept : part(fn) {}
        /// What only runs with this side.
        OptionalPart part;
        /// Its value.
        BExprPtr value;
        /// It already creates its object at object_.
        bool creates = false;
    };

    /// Binds `written`. If it creates an object, the other side will create its own there too.
    void bind_side(const ast::Expr& written, Side& side);
    /// From now on, the object is a temporary of the slot `offset`.
    void create_at(std::uint32_t offset, TypeRef type);
    /// One of the two objects that the sides name, if they can be the same expression.
    BExprPtr named_object();
    /// The class of the object, when none of the sides creates it yet.
    [[nodiscard]] std::optional<TypeRef> common_class() const;
    /// Makes `side` create its object at object_, from its value.
    bool create(Side& side);
    /// The object that both sides create.
    BExprPtr created_object();
    /// Neither side is an object: a number, a pointer...
    BExprPtr scalar();
    /// The expression itself, once both sides are ready.
    BExprPtr finish(TypeRef type, bool lvalue);
    /// Reports that the two sides have nothing in common. @return null
    BExprPtr refuse();
    /// How many temporaries there are now.
    [[nodiscard]] std::size_t temporaries() const;

    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// Where the expression is written.
    SourceRange range_;
    /// The class of the object that both sides create.
    TypeRef type_;
    /// Where they create it.
    std::function<BExprPtr()> object_;
    /// The frame slot of the object, if it is a temporary.
    std::optional<std::uint32_t> slot_;
    /// See in_place().
    bool in_place_ = false;
    /// `c`.
    BExprPtr condition_;
    /// `a`.
    Side then_;
    /// `b`.
    Side else_;
};

}  // namespace cppi::sema
