#pragma once

/// @file MemberLookup.hpp
/// @brief Finds a member (field or member functions) by name in a class and its
/// bases, the way C++ name lookup does: a name in the class hides names in its
/// bases; the same name in two different base subobjects is ambiguous.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/ClassHierarchy.hpp"
#include "sema/TypeTable.hpp"

#include "ast/Stmt.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace cppi::sema {

/// What a member name lookup found.
struct MemberResult {
    /// Nothing, a field, member functions, or the name in several bases.
    enum class Kind : std::uint8_t { None, Field, Methods, Ambiguous };
    /// What was found.
    Kind kind = Kind::None;
    std::uint32_t owner = 0;                              ///< record that declares it
    const FieldInfo* field = nullptr;                     ///< Field
    const std::vector<std::uint32_t>* methods = nullptr;  ///< Methods: function ids
    ast::Access access = ast::Access::Public;             ///< effective access through the inheritance path
    /// The class that `access` is about: `owner`, or the one that inherits privately from it.
    std::uint32_t holder = 0;
};

/// Finds members by name in a class and its bases, and checks access.
class MemberLookup {
public:
    /// @param types     The type table holding the records.
    /// @param hierarchy Base class questions.
    MemberLookup(const TypeTable& types, const ClassHierarchy& hierarchy) noexcept
        : types_(types), hierarchy_(hierarchy) {}

    /// Looks `name` up in `record` and its bases, as C++ name lookup does.
    [[nodiscard]] MemberResult find(std::uint32_t record, std::string_view name) const;

    /// Every field and method name reachable from `record` (suggestions).
    [[nodiscard]] std::vector<std::string> names(std::uint32_t record) const;

    /// Can code inside `context` (a member function of that record, or none) that the
    /// classes `friend_of` name as a friend use a member of `owner` with `access`?
    [[nodiscard]] bool accessible(ast::Access access, std::uint32_t owner, std::optional<std::uint32_t> context,
                                  std::span<const std::uint32_t> friend_of = {}) const;

private:
    /// Appends to `found` the declarations of `name` visible from `record`,
    /// stopping at the first class that declares it on each path. `heir` is the last
    /// class of the path that inherits privately, if any.
    void search(std::uint32_t record, std::string_view name, ast::Access path_access, std::optional<std::uint32_t> heir,
                std::vector<MemberResult>& found) const;

    /// The type table.
    const TypeTable& types_;
    /// Base class questions.
    const ClassHierarchy& hierarchy_;
};

}  // namespace cppi::sema
