#pragma once

/// @file UsingBinder.hpp
/// @brief Binds what gives a name another place: using-declarations and namespace aliases.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/AnalysisContext.hpp"
#include "sema/TypeInfo.hpp"

#include "ast/Stmt.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cppi::sema {

/// Adds to a scope the names that a program takes from a namespace, from an enum or from a base class.
class UsingBinder {
public:
    /// @param ctx The shared analysis state.
    explicit UsingBinder(AnalysisContext& ctx) noexcept : ctx_(ctx) {}

    /// `using std::cout;`, `using namespace std;`, `using enum Color;`, `using Color::Red;`.
    /// @return The enumerators that the current scope has now.
    std::vector<std::string> bind(const ast::UsingDecl& u, SourceRange range);
    /// `namespace fa = farm::animals;`.
    void bind(const ast::NamespaceAlias& alias, SourceRange range);
    /// What class `record` takes from its bases: `using Base::grow;`, `using Base::Base;`.
    void bind_members(std::uint32_t record, const ast::RecordDef& def);

private:
    /// Adds the enumerators of the enum `type` to the current scope: all of them, or only the one called `only`.
    std::vector<std::string> add_enumerators(TypeRef type, std::string_view only, SourceRange range);
    /// The data member or the member functions of `base` that `u` names, in class `record` too.
    void take_member(std::uint32_t record, std::uint32_t base, const ast::MemberUsing& u);
    /// The constructors of `base`, as constructors of class `record` with the same parameters.
    void inherit_constructors(std::uint32_t record, std::uint32_t base, SourceRange range);

    /// The shared analysis state.
    AnalysisContext& ctx_;
};

}  // namespace cppi::sema
