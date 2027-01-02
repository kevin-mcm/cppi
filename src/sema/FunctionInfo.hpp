#pragma once

/// @file FunctionInfo.hpp
/// @brief A function the player declared: its signature, and where it lives.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/TypeInfo.hpp"

#include "ast/Stmt.hpp"

#include <cppi/SourceRange.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace cppi::sema {

class Scope;

/// A parameter of a function the player declared.
struct ParamInfo {
    /// Parameter name (may be empty).
    std::string name;
    TypeRef type = 0;  ///< as declared (may be a reference type)
    /// Default argument, or nullptr (valid during analysis only).
    const ast::Expr* default_value = nullptr;
    /// What was visible where the default argument is written: its names mean that, wherever the call is.
    std::shared_ptr<const std::vector<Scope*>> default_home;
    /// Where it is declared.
    SourceRange range;
};

/// A function of the program: player, library, implicit or template instance.
struct FunctionInfo {
    std::string name;     ///< `move`
    std::string display;  ///< `Robot::move`, for messages
    /// Return type.
    TypeRef return_type = 0;
    /// Its body, which nobody has bound yet, decides what it returns: PendingBodies::deduce().
    bool return_pending = false;
    /// It did not say it, because it has errors: what uses a call to it has nothing to add.
    bool return_unknown = false;
    /// Parameters, in order.
    std::vector<ParamInfo> params;
    /// Has a body.
    bool defined = false;
    /// Where it is declared.
    SourceRange range;
    const ast::FunctionDecl* decl = nullptr;  ///< valid during analysis only

    // Member functions
    /// Member functions: the class they belong to.
    std::optional<std::uint32_t> record;
    /// `const` member function.
    bool is_const = false;
    /// Virtual (declared so, or overriding a virtual function).
    bool is_virtual = false;
    /// Pure virtual (`= 0`).
    bool is_pure = false;
    /// Static member function.
    bool is_static = false;
    /// A constructor.
    bool is_constructor = false;
    /// A destructor.
    bool is_destructor = false;
    /// Member access.
    ast::Access access = ast::Access::Public;

    /// The classes that name it as a friend: it can use what is private in them.
    std::vector<std::uint32_t> friend_of;
    /// A friend defined inside a class: that class, whose names it can use as a member function does.
    std::optional<std::uint32_t> written_in;

    bool library = false;  ///< part of the standard library prelude
    bool deleted = false;  ///< `= delete`, or an implicit member that cannot exist: choosing it is an error
    /// An implicit copy that cannot exist: the first member or base that cannot be copied, if that is why.
    std::string deleted_member;
    /// `explicit` constructor or conversion operator.
    bool is_explicit = false;
    bool is_constexpr = false;  ///< may run at compile time (ConstexprInterpreter)
    bool is_consteval = false;  ///< C++20 immediate function: every call is a constant

    /// Member functions the compiler writes itself, member by member.
    /// EqualityComparison and ThreeWayComparison: a defaulted operator== or
    /// operator<=> (C++20), compared member by member.
    enum class Implicit : std::uint8_t {
        None,
        CopyConstructor,
        MoveConstructor,
        CopyAssignment,
        MoveAssignment,
        DefaultConstructor,
        InheritedConstructor,
        EqualityComparison,
        ThreeWayComparison
    };
    /// Which implicit member function it is, if any.
    Implicit implicit = Implicit::None;
    /// InheritedConstructor (`using Base::Base;`): the constructor of the base that it calls.
    std::optional<std::uint32_t> inherited;
    /// `[[nodiscard]]`, `[[deprecated]]`: in any of its declarations.
    ast::Attributes attributes;

    // Templates: the instantiation this function came from
    /// The template it was instantiated from, if any.
    std::optional<std::uint32_t> template_id;
    /// It, or the class it is a member of, was made from a template.
    bool instance = false;
};

}  // namespace cppi::sema
