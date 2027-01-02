#pragma once

/// @file TypeResolver.hpp
/// @brief Turns the types written in the source (`const int* p[3]`) into
/// TypeRefs.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/AnalysisContext.hpp"
#include "sema/Symbol.hpp"
#include "sema/TypeInfo.hpp"

#include "ast/Expr.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cppi::sema {

/// A resolved type plus what the declaration says about it.
struct ResolvedType {
    /// The type.
    TypeRef type = 0;
    bool is_const = false;  ///< the declared object itself is const (for arrays: its elements)
    bool is_auto = false;   ///< `auto`: the caller deduces the type from the initializer
};

/// Resolves types written in the source into TypeRefs.
class TypeResolver {
public:
    /// Largest object the VM can hold, in cells.
    static constexpr std::uint32_t kMaxObjectCells = 1U << 20;

    /// @param ctx The shared analysis state.
    explicit TypeResolver(AnalysisContext& ctx) noexcept : ctx_(ctx) {}

    /// What `name` is in the scope written before it (`farm::Barn`, `std::vector<int>::iterator`,
    /// `::count`), or wherever it is visible without one; nullptr if nothing has that name.
    /// A wrong scope (`Bag<int>::type`, without a Bag) and a name that the class keeps private are
    /// reported, and give a poisoned symbol.
    [[nodiscard]] Symbol* find(const std::vector<std::string>& scope, const ast::TypeSpec* scope_class,
                               std::string_view name, SourceRange range);
    /// find() for a TypeSpec, an Identifier or a CallExpr: what its scope and `name` mean.
    template <class Named>
    [[nodiscard]] Symbol* find(const Named& named, std::string_view name, SourceRange range) {
        return find(named.scope, named.scope_class.get(), name, range);
    }
    /// What the scope itself is: the class `Base` of `Base::move()`, the enum of `Color::Red`.
    [[nodiscard]] Symbol* find_scope(const std::vector<std::string>& scope, const ast::TypeSpec* scope_class,
                                     SourceRange range);

    /// The class that a member defined outside it names (`Engine::Parts`), whatever its access there;
    /// nullopt after reporting that it is not one.
    [[nodiscard]] std::optional<std::uint32_t> find_class(const std::vector<std::string>& scope,
                                                          const ast::TypeSpec* scope_class, SourceRange range);

    /// The base type named by `spec`, or nullopt after reporting why.
    [[nodiscard]] std::optional<ResolvedType> resolve_spec(const ast::TypeSpec& spec);

    /// Applies a declarator's pointers, references and array bounds.
    /// Arrays without a bound get count 0 (deduced from an initializer).
    [[nodiscard]] std::optional<ResolvedType> apply(ResolvedType base, const ast::Declarator& declarator);

    /// resolve_spec() then apply().
    [[nodiscard]] std::optional<ResolvedType> resolve(const ast::TypeSpec& spec, const ast::Declarator& declarator);
    /// resolve() for a complete written type.
    [[nodiscard]] std::optional<ResolvedType> resolve(const ast::TypeDesc& desc) {
        return resolve(desc.spec, desc.declarator);
    }

    /// A parameter's type: arrays and functions decay to pointers.
    [[nodiscard]] TypeRef adjust_parameter(const ResolvedType& resolved);

private:
    /// What is declared with `type`, a template argument or what a name stands for.
    [[nodiscard]] ResolvedType declared(TypeRef type, bool is_const) const;
    /// The builtin type spelled `name` ("int", "unsigned long"...), or nullopt.
    [[nodiscard]] std::optional<TypeRef> builtin(const std::string& name) const;

    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// What find() gives after reporting an error.
    Symbol poisoned_;
    /// What find_scope() gives for the instance of a class template.
    Symbol instance_;
};

}  // namespace cppi::sema
