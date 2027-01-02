#pragma once

/// @file TemplateInfo.hpp
/// @brief A function or class template, and the instances made from it.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/TypeInfo.hpp"

#include "ast/Stmt.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace cppi::sema {

/// Forward declaration (see Scope.hpp).
class Scope;

/// A template (function, class, member function or concept) and its instances.
struct TemplateInfo {
    /// Template name.
    std::string name;
    /// Parameter names.
    std::vector<std::string> params;
    std::vector<const ast::TypeDesc*> defaults;  ///< per parameter, null if it has none
    /// Per parameter: the type of a non-type parameter (`int` in `int N`), null for a type.
    std::vector<const ast::TypeSpec*> value_types;
    std::vector<bool> packs;                    ///< per parameter: `class... Ts`, any number of arguments
    const ast::Stmt* inner = nullptr;           ///< the FunctionDef, RecordDef... (valid during analysis)
    const ast::FunctionDecl* method = nullptr;  ///< member function templates: the declaration
    std::optional<std::uint32_t> record;        ///< member function templates: the class
    /// `[](auto x) { ... }`: the call operator of a generic lambda. Its
    /// parameters are named auto#0, auto#1... in order of appearance.
    bool generic_lambda = false;
    bool lambda_const = true;      ///< not `mutable`
    bool lambda_deduce = false;    ///< return type deduced from the body
    std::size_t lambda_autos = 0;  ///< how many of its parameters are `auto`: the last ones of `params`
    /// A class template.
    bool is_class = false;
    /// `template <class T> using Grid = std::vector<std::vector<T>>;`: the type that it stands for.
    const ast::TypeDesc* alias = nullptr;
    /// `template <class T> constexpr T pi = T(3.14159);`: the declaration of the variable.
    const ast::DeclStmt* variable = nullptr;
    std::map<std::vector<TypeRef>, Symbol> variables;  ///< instance args -> the variable
    // Specializations: each is a template of its own, with its own parameters.
    const std::vector<ast::TypeDesc>* pattern = nullptr;        ///< one: what it is written for, `Box<T*>`
    std::uint32_t primary = 0;                                  ///< one: the template that it specializes
    std::vector<std::uint32_t> specializations;                 ///< those of this template with parameters left
    std::map<std::vector<TypeRef>, std::uint32_t> specialized;  ///< `template <>`: args -> the specialization
    std::vector<std::uint32_t> guides;                          ///< class templates: their deduction guides
    /// Arguments that no program has: what fits them fits any (see TemplateEngine::invented()).
    std::vector<TypeRef> invented;
    // C++20 constraints: a concept, or the constraints a template's arguments must meet.
    /// A concept.
    bool is_concept = false;
    const ast::Expr* concept_expr = nullptr;                                ///< `concept C = <expr>;`
    std::map<std::vector<TypeRef>, bool> satisfied;                         ///< concepts: results so far
    std::vector<std::pair<std::size_t, const ast::TypeSpec*>> constrained;  ///< `Number T`: (param, concept)
    std::vector<const ast::Expr*> requirements;                             ///< requires-clauses
    /// Class templates: their members defined outside (`template <class T> T Box<T>::get() { ... }`).
    std::vector<const ast::TemplateDecl*> outside;
    std::optional<std::uint32_t> member_of;  ///< a class template declared in a class: the class
    bool library = false;                    ///< declared by the standard library prelude
    std::vector<Scope*> home;                ///< scopes visible where it was declared
    /// Function templates: see ast::TemplateDecl::signature.
    std::string signature;
    /// A function template declared before its definition: the definition...
    const ast::FunctionDecl* definition = nullptr;
    std::vector<std::string> definition_params;  ///< ...as it calls the parameters...
    std::vector<Scope*> definition_home;         ///< ...and what is visible there
    /// The classes that name it as a friend: so are all its instances.
    std::vector<std::uint32_t> friend_of;
    /// `friend class Box<int>;`: the instances, which may not exist yet, that a class names as friends.
    std::vector<std::pair<std::vector<TypeRef>, std::uint32_t>> friend_instances;
    /// True if it has a parameter that is a pack.
    [[nodiscard]] bool variadic() const { return std::ranges::find(packs, true) != packs.end(); }
    std::map<std::vector<TypeRef>, std::uint32_t> functions;  ///< instance args -> function id
    std::map<std::vector<TypeRef>, TypeRef> classes;          ///< instance args -> record type (or alias's type)
};

}  // namespace cppi::sema
