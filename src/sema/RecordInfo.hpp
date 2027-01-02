#pragma once

/// @file RecordInfo.hpp
/// @brief A struct or class: its fields, bases, member functions and layout.
///
/// Layout is measured in VM cells (one scalar per cell) and, for sizeof, in the
/// bytes a typical 64-bit compiler would use.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/TypeInfo.hpp"

#include "ast/Stmt.hpp"

#include <cppi/SourceRange.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace cppi::sema {

/// Forward declaration (see Scope.hpp).
class Scope;

/// A data member of a record.
struct FieldInfo {
    /// Field name.
    std::string name;
    /// Its type.
    TypeRef type = 0;
    /// Declared `const`.
    bool is_const = false;
    /// Declared `mutable`: it can change in a const object.
    bool is_mutable = false;
    std::uint32_t offset = 0;  ///< in cells, from the start of the record
    /// Member access.
    ast::Access access = ast::Access::Public;
    const ast::VarDeclarator* default_init = nullptr;  ///< `int hp = 100;` (C++11)
    /// The scopes that `default_init` sees: those of where the class is written, and its own.
    std::shared_ptr<const std::vector<Scope*>> default_home;
    /// Where it is declared.
    SourceRange range;
    bool deref = false;  ///< the cell points to the object: a reference, or a lambda's capture by reference
    /// The type of a member that is a reference; `type` is then the pointer that the object keeps.
    std::optional<TypeRef> reference;
};

/// A direct base class of a record.
struct BaseInfo {
    std::uint32_t record = 0;  ///< index in the TypeTable's record list
    /// The base's type.
    TypeRef type = 0;
    std::uint32_t offset = 0;  ///< cells; for virtual bases, the offset in this class as a complete object
    /// Virtual inheritance.
    bool is_virtual = false;
    /// Inheritance access.
    ast::Access access = ast::Access::Public;
    /// Where it is written.
    SourceRange range;
};

/// One entry of a virtual table: which function runs for a virtual call,
/// and where the subobject it expects as `this` sits in the complete object.
struct VirtualSlot {
    /// Name of the virtual function.
    std::string name;
    /// The final overrider.
    std::uint32_t function = 0;
    std::uint32_t this_offset = 0;  ///< cells from the complete object to the overrider's class
    /// The overrider is pure virtual (calling it is undefined behavior).
    bool is_pure = false;
};

/// Everything known about a struct or class: members, bases, layout and
/// virtual tables.
struct RecordInfo {
    /// Class name: "Point", "Box<int>", "List::Node".
    std::string name;
    /// The name its definition gives it, which its constructors have too: "Box", "Node".
    std::string own_name;
    Scope* home = nullptr;     ///< the namespace it was declared in (argument-dependent lookup)
    Scope* statics = nullptr;  ///< static data members, static member functions and types
    /// The class that this one is a member of (`struct List { struct Node { ... }; };`).
    std::optional<std::uint32_t> outer;
    /// The class whose private members this one can use too: `outer`, or the one of the member
    /// function that a lambda or a local class is written in ([class.local], [class.access.nest]).
    std::optional<std::uint32_t> enclosing;
    /// The classes that name it as a friend: its code can use what is private in them.
    std::vector<std::uint32_t> friend_of;
    /// The functions that it declares as friends: a call finds them through an argument of this class.
    std::vector<std::uint32_t> friends;
    /// Declared with `class` (private by default).
    bool is_class = false;
    /// The definition has been seen.
    bool complete = false;
    /// Declared by the standard library: messages do not name its fields.
    bool library = false;
    /// The `value_type` of a class of the library: what a container has, for debuggers.
    TypeRef element = 0;
    /// Declared `final`.
    bool is_final = false;
    bool nodiscard = false;  ///< `struct [[nodiscard]] Result`: a warning where one that a function returns is not used
    /// The type of `&Class::function`: the function that it stands for (see DeclarationBinder::member_pointer).
    std::optional<std::uint32_t> member_function;
    /// Where it is declared.
    SourceRange range;

    std::vector<FieldInfo> fields;                                           ///< own fields only, in declaration order
    std::vector<BaseInfo> bases;                                             ///< direct bases, in declaration order
    std::map<std::string, std::vector<std::uint32_t>, std::less<>> methods;  ///< name -> function ids
    std::map<std::string, std::vector<std::uint32_t>, std::less<>> method_templates;  ///< name -> template ids
    std::map<std::string, ast::Access, std::less<>> taken;  ///< `using Base::grow;`: the access that it has here
    std::vector<std::uint32_t> constructors;  ///< including the implicit copy and move constructors, if written
    /// The implicit default constructor, written when `new` needs one (see
    /// DeclarationBinder::implicit_default_constructor). Not in `constructors`.
    std::optional<std::uint32_t> implicit_default_constructor;
    bool user_constructors = false;  ///< the class declares constructors itself
    /// The destructor, if any.
    std::optional<std::uint32_t> destructor;
    /// Copies are plain cell copies (no copy constructor runs anywhere inside).
    bool trivial_copy = true;
    /// Assignments are plain cell copies (no operator= runs anywhere inside).
    bool trivial_assign = true;
    /// Creating one without an initializer does nothing: there is no constructor
    /// (other than `A() = default;`), member initializer or header anywhere inside.
    bool plain_init = false;

    /// Has a header cell (it, or a base, declares virtual functions or has
    /// virtual bases). The header lives at offset 0 of the subobject.
    bool has_header = false;
    /// Has a pure virtual function that is not overridden.
    bool is_abstract = false;

    std::uint32_t size = 0;       ///< cells, as a complete object (virtual bases included)
    std::uint32_t nv_size = 0;    ///< cells, as a base subobject (virtual bases excluded)
    std::uint32_t byte_size = 0;  ///< sizeof
    /// alignof
    std::uint32_t byte_align = 1;

    /// Virtual functions this class declares or overrides, in declaration
    /// order. A virtual call names (owner class, index in this list).
    std::vector<std::uint32_t> virtual_functions;

    /// Complete-object layout: where each virtual base sits.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> virtual_base_offsets;  ///< (record, offset)

    /// Complete-object dispatch: for each polymorphic subobject (its offset),
    /// the final overrider of each of its class's virtual functions.
    struct Subobject {
        /// Cells from the complete object to the subobject.
        std::uint32_t offset = 0;
        /// The subobject's class.
        std::uint32_t record = 0;
        /// Its virtual table.
        std::vector<VirtualSlot> slots;
    };
    /// Every polymorphic subobject.
    std::vector<Subobject> subobjects;
};

}  // namespace cppi::sema
