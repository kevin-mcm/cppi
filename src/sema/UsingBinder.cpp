/// @file UsingBinder.cpp
/// @brief Implementation of UsingBinder.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/UsingBinder.hpp"

#include "sema/DeclarationBinder.hpp"
#include "sema/ExpressionBinder.hpp"
#include "sema/FunctionInfo.hpp"
#include "sema/MemberLookup.hpp"
#include "sema/RecordInfo.hpp"
#include "sema/Scope.hpp"
#include "sema/Symbol.hpp"
#include "sema/TypeResolver.hpp"
#include "sema/TypeTable.hpp"
#include "support/DiagnosticFactory.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>

namespace cppi::sema {

using detail::DiagnosticFactory;

std::vector<std::string> UsingBinder::bind(const ast::UsingDecl& u, SourceRange range) {
    if (u.directive) {
        std::vector<std::string> path = u.scope;
        path.push_back(u.name);
        if (Scope* const space = ctx_.symbols.find_namespace(path)) {
            ctx_.symbols.current().add_using(space);
        } else {
            ctx_.report(DiagnosticFactory::unknown_identifier(range, u.name, std::nullopt));
        }
        return {};
    }
    const TypeTable& types = ctx_.types;
    const Symbol* const target =
        u.scope.empty() ? ctx_.symbols.lookup(u.name) : ctx_.symbols.lookup_qualified(u.scope, u.name);
    if (u.is_enum) {
        if (target != nullptr && target->kind == SymbolKind::Type && types.is_enum(target->type)) {
            return add_enumerators(target->type, {}, range);
        }
        ctx_.report(DiagnosticFactory::unknown_type(range, u.name, std::nullopt));
        return {};
    }
    if (target == nullptr) {  // `using Color::Red;`
        const Symbol* const scope = ctx_.type_resolver->find_scope(u.scope, nullptr, range);
        if (scope != nullptr && scope->kind == SymbolKind::Type && types.is_enum(scope->type)) {
            return ctx_.features.allow(Feature::UsingEnum, range) ? add_enumerators(scope->type, u.name, range)
                                                                  : std::vector<std::string>{};
        }
        if (scope == nullptr || scope->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::unknown_identifier(range, u.name, std::nullopt));
        }
        return {};
    }
    if (ctx_.symbols.current().add(u.name, *target) == nullptr) {
        ctx_.report(DiagnosticFactory::redefinition(range, u.name));
    }
    return {};
}

std::vector<std::string> UsingBinder::add_enumerators(TypeRef type, std::string_view only, SourceRange range) {
    std::vector<std::string> added;
    for (const auto& [name, value] : ctx_.types.enum_info(type).enumerators) {
        if (!only.empty() && name != only) {
            continue;
        }
        Symbol enumerator;
        enumerator.kind = SymbolKind::Constant;
        enumerator.type = type;
        enumerator.value = value;
        enumerator.range = range;
        if (ctx_.symbols.current().add(name, enumerator) == nullptr) {
            const Symbol* const known = ctx_.symbols.current().find(name);
            if (known == nullptr || known->kind != SymbolKind::Constant || known->type != type) {
                ctx_.report(DiagnosticFactory::redefinition(range, name));
            }
        }
        added.push_back(name);
    }
    if (added.empty() && !only.empty()) {
        ctx_.report(DiagnosticFactory::no_member(range, ctx_.types.name(type), std::string(only), std::nullopt));
    }
    return added;
}

void UsingBinder::bind(const ast::NamespaceAlias& alias, SourceRange range) {
    Scope* const space = ctx_.symbols.find_namespace(alias.target);
    if (space == nullptr || space->kind() == Scope::Kind::Class) {
        ctx_.report(DiagnosticFactory::unknown_identifier(range, alias.target.back(), std::nullopt));
        return;
    }
    Symbol name;
    name.kind = SymbolKind::Namespace;
    name.range = alias.name_range;
    name.scope = space;
    Scope& scope = ctx_.symbols.current();
    if (scope.add(alias.name, name) == nullptr) {
        const Symbol* const known = scope.find(alias.name);
        if (known == nullptr || known->kind != SymbolKind::Namespace || known->scope != space) {
            ctx_.report(DiagnosticFactory::redefinition(alias.name_range, alias.name));
        }
    }
}

// =============================================================================
// Members of a base class
// =============================================================================

void UsingBinder::bind_members(std::uint32_t record, const ast::RecordDef& def) {
    for (const ast::MemberUsing& u : def.usings) {
        const auto base = ctx_.type_resolver->find_class(u.scope, u.scope_class.get(), u.range);
        if (!base) {
            continue;
        }
        if (*base == record || !ctx_.hierarchy.find_base(record, *base)) {
            ctx_.report(DiagnosticFactory::declaration_not_allowed(u.range, "using-declaration of another class"));
            continue;
        }
        // `using Base::Base;`, `using Super::Super;` with another name for it.
        if (u.name == ctx_.types.record_at(*base).own_name || u.name == u.scope.back()) {
            if (ctx_.features.allow(Feature::InheritedConstructors, u.range)) {
                inherit_constructors(record, *base, u.range);
            }
        } else {
            take_member(record, *base, u);
        }
    }
}

void UsingBinder::take_member(std::uint32_t record, std::uint32_t base, const ast::MemberUsing& u) {
    TypeTable& types = ctx_.types;
    const MemberResult found = ctx_.expressions->members().find(base, u.name);
    const RecordInfo& from = types.record_at(base);
    const auto templates = from.method_templates.find(u.name);
    const bool has_templates = templates != from.method_templates.end();
    if (found.kind != MemberResult::Kind::Field && found.kind != MemberResult::Kind::Methods && !has_templates) {
        // A type or a static member: the class has the names of its bases already.
        if (from.statics == nullptr || ctx_.symbols.lookup_inside(*from.statics, {}, u.name) == nullptr) {
            ctx_.report(DiagnosticFactory::no_member(u.range, from.name, u.name, std::nullopt));
        }
        return;
    }
    RecordInfo& to = types.record_at(record);
    to.taken.insert_or_assign(u.name, u.access);
    if (has_templates) {
        std::ranges::copy(templates->second, std::back_inserter(to.method_templates[u.name]));
    }
    if (found.kind != MemberResult::Kind::Methods) {
        return;  // a data member: MemberLookup finds it in the base
    }
    // All of them are candidates with the ones of the class, which replace the ones of the base with the
    // same parameters ([namespace.udecl]).
    std::vector<std::uint32_t>& own = to.methods[u.name];
    for (const std::uint32_t id : *found.methods) {
        const FunctionInfo& fn = ctx_.functions[id];
        const bool replaced = std::ranges::any_of(own, [&](std::uint32_t other) {
            const FunctionInfo& mine = ctx_.functions[other];
            return mine.is_const == fn.is_const &&
                   std::ranges::equal(mine.params, fn.params, {}, &ParamInfo::type, &ParamInfo::type);
        });
        if (!replaced) {
            own.push_back(id);
        }
    }
}

void UsingBinder::inherit_constructors(std::uint32_t record, std::uint32_t base, SourceRange range) {
    TypeTable& types = ctx_.types;
    const bool declared = types.record_at(record).user_constructors;
    bool without_arguments = !types.record_at(base).user_constructors;
    for (const std::uint32_t id : std::vector(types.record_at(base).constructors)) {
        const FunctionInfo& from = ctx_.functions[id];
        const TypeRef first = from.params.empty() ? TypeTable::kVoid : from.params.front().type;
        const bool copies = types.is_reference(first) && types.info(first).target == types.record_type(base);
        if (from.params.empty() || copies) {  // these are not inherited ([class.inhctor.init])
            without_arguments = without_arguments || (from.params.empty() && !from.deleted);
            continue;
        }
        const bool replaced = std::ranges::any_of(types.record_at(record).constructors, [&](std::uint32_t other) {
            return std::ranges::equal(ctx_.functions[other].params, from.params, {}, &ParamInfo::type,
                                      &ParamInfo::type);
        });
        if (replaced) {
            continue;
        }
        FunctionInfo info;
        info.params = from.params;
        for (std::size_t i = 0; i < info.params.size(); ++i) {
            info.params[i].name = "__argument@" + std::to_string(i);
        }
        info.access = from.access;
        info.deleted = from.deleted;
        info.is_explicit = from.is_explicit;
        info.is_constexpr = from.is_constexpr;
        info.inherited = id;
        ctx_.declarations->add_implicit_constructor(record, std::move(info), range);
    }
    if (!declared && without_arguments) {  // the class has its own default constructor still
        ctx_.declarations->add_implicit_constructor(record, {}, range);
    }
    types.record_at(record).user_constructors = true;
}

}  // namespace cppi::sema
