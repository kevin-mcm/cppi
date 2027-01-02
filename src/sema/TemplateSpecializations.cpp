/// @file TemplateSpecializations.cpp
/// @brief The part of TemplateEngine about specializations: what each one is for, which one is used,
/// and which function template is for less than another. Also variable templates and deduction guides.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/DeclarationBinder.hpp"
#include "sema/ExpressionBinder.hpp"
#include "sema/LibraryScope.hpp"
#include "sema/Nesting.hpp"
#include "sema/OverloadResolver.hpp"
#include "sema/TemplateEngine.hpp"
#include "sema/TemplateMatcher.hpp"
#include "sema/TypeResolver.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/Trial.hpp"

#include <algorithm>
#include <utility>

namespace cppi::sema {

using detail::DiagnosticFactory;

// =============================================================================
// Declarations
// =============================================================================

bool TemplateEngine::specialize(Symbol* symbol, const ast::TemplateDecl& decl,
                                const std::vector<ast::TypeDesc>& pattern, const std::string& name, SourceRange range) {
    const bool is_class = std::holds_alternative<ast::RecordDef>(decl.inner->node);
    const bool known = symbol != nullptr && symbol->kind == SymbolKind::Template &&
                       (is_class ? templates_[symbol->templates.front()].is_class
                                 : templates_[symbol->templates.front()].variable != nullptr);
    if (!known) {
        if (symbol == nullptr || symbol->kind != SymbolKind::Poisoned) {
            ctx_.report(is_class ? DiagnosticFactory::unknown_type(range, name, std::nullopt)
                                 : DiagnosticFactory::unknown_identifier(range, name, std::nullopt));
        }
        return false;
    }
    const std::uint32_t primary = symbol->templates.front();
    TemplateInfo& t = templates_[primary];
    TemplateInfo info;
    set_parameters(info, decl.params);
    info.name = t.name;
    info.is_class = is_class;
    info.member_of = t.member_of;
    info.inner = decl.inner.get();
    info.variable = std::get_if<ast::DeclStmt>(&decl.inner->node);
    // `template <> struct farm::Price<Cow> { ... };` sees the names of farm.
    info.home = is_class && !std::get<ast::RecordDef>(decl.inner->node).scope.empty() ? t.home : ctx_.symbols.lasting();
    info.library = ctx_.library_depth > 0;
    info.pattern = &pattern;
    info.primary = primary;
    if (!collect_constraints(info, decl.params, decl.requires_clause.get(), nullptr, range) || !check_packs(info)) {
        return false;
    }
    const auto id = static_cast<std::uint32_t>(templates_.size());
    if (!decl.params.empty()) {
        templates_.push_back(std::move(info));
        t.specializations.push_back(id);
        return true;
    }
    // `template <>`: for these arguments only.
    auto written = written_args(t, pattern);
    if (!written) {
        return false;
    }
    const auto args = complete_args(t, std::move(*written), range);
    if (!args) {
        ctx_.report(DiagnosticFactory::template_deduction(range, name));
        return false;
    }
    const auto before = t.specialized.find(*args);
    const auto* const def = std::get_if<ast::RecordDef>(&decl.inner->node);
    if (before != t.specialized.end() && def != nullptr && def->has_body && !t.classes.contains(*args)) {
        templates_[before->second].inner = info.inner;  // after `template <> class Box<bool>;`
    } else if (before != t.specialized.end() || t.classes.contains(*args) || t.variables.contains(*args)) {
        const bool again = def != nullptr && !def->has_body;
        if (!again) {  // another one, or what the template makes is in use already
            ctx_.report(DiagnosticFactory::redefinition(range, display(t, *args)));
        }
        return again;
    } else {
        templates_.push_back(std::move(info));
        t.specialized[*args] = id;
    }
    // It has no parameters left: what is wrong in it is so whether it is used or not.
    if (def != nullptr) {
        return !def->has_body || instantiate_class(primary, *args, range).has_value();
    }
    return instantiate_variable(primary, *args, range) != nullptr;
}

bool TemplateEngine::specialize_function(const ast::FunctionDecl& fn, SourceRange range) {
    const std::string& name = fn.declarator.name;
    const SourceRange name_range = fn.declarator.range;
    Symbol* const symbol = ctx_.type_resolver->find(fn.scope, nullptr, name, name_range);
    if (symbol == nullptr || symbol->templates.empty() || !is_function(templates_[symbol->templates.front()])) {
        if (symbol == nullptr || symbol->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::unknown_function(name_range, name, std::nullopt));
        }
        return false;
    }
    const auto wanted = ctx_.declarations->signature(fn);
    if (!wanted) {
        return false;
    }
    std::optional<Source> source;
    for (const std::uint32_t id : std::vector(symbol->templates)) {
        const TemplateInfo& t = templates_[id];
        const ast::FunctionDecl& general = function_decl(t);
        const detail::Trial trial(ctx_.sink);
        const auto written =
            fn.declarator.arguments ? written_args(t, *fn.declarator.arguments) : std::vector<TypeRef>{};
        TemplateMatcher matcher(ctx_, t);
        if (!written || !matcher.give(*written) || !matcher.signature(general, wanted->first, wanted->second)) {
            continue;
        }
        auto args = collect(t, matcher.bindings());
        if (!args || unsatisfied(t, *args, range) || parameter_types(t, *args) != wanted->first) {
            continue;
        }
        if (!source || template_more_specialized(id, source->id)) {
            source = Source{id, std::move(*args)};
        }
    }
    if (!source) {
        ctx_.report(DiagnosticFactory::template_deduction(name_range, name));
        return false;
    }
    TemplateInfo& t = templates_[source->id];
    std::optional<std::uint32_t> function;
    if (const auto known = t.functions.find(source->args); known != t.functions.end()) {
        function = known->second;
        const bool declared = t.specialized.contains(source->args) && !ctx_.functions[*function].defined;
        if (!declared && fn.body) {  // another one, or what the template makes is in use already
            ctx_.report(DiagnosticFactory::redefinition(name_range, display(t, source->args)));
            return false;
        }
    } else {
        function = ctx_.declarations->instantiate_function(fn, display(t, source->args), [&](std::uint32_t id) {
            t.functions[source->args] = id;
            t.specialized[source->args] = id;
            ctx_.functions[id].template_id = source->id;
            ctx_.functions[id].friend_of = t.friend_of;
        });
    }
    if (function && fn.body) {
        ctx_.declarations->define_body(*function, &fn);
    }
    return function.has_value();
}

bool TemplateEngine::specialize_member(const ast::TemplateDecl& decl, const ast::TypeSpec& owner) {
    const auto type = instantiate_type(owner);
    if (!type || !ctx_.types.is_record(*type)) {
        return false;
    }
    const std::uint32_t record = ctx_.types.info(*type).decl;
    if (const auto* const fn = std::get_if<ast::FunctionDef>(&decl.inner->node)) {
        return ctx_.declarations->specialize_method(record, fn->decl);
    }
    const auto& variable = std::get<ast::DeclStmt>(decl.inner->node);
    return ctx_.declarations->specialize_static(record, variable.type, variable.vars.front());
}

std::optional<std::uint32_t> TemplateEngine::owner_template(std::uint32_t id, const ast::TemplateDecl& decl,
                                                            const ast::TypeSpec& owner) {
    const auto names = [&] {
        std::vector<std::string> out;
        out.reserve(decl.params.size());
        for (const ast::TemplateParam& param : decl.params) {
            out.push_back(param.name);
        }
        return out;
    }();
    // The arguments that it writes, with what only `candidate` can mean by its parameters.
    const auto written = [&](std::uint32_t candidate) -> std::optional<std::vector<TypeRef>> {
        const std::vector<TypeRef> own = invented(candidate);
        const detail::Trial trial(ctx_.sink);
        const auto* const args = expanded(templates_[candidate], own, owner.template_args, names);
        if (args == nullptr) {
            return std::nullopt;
        }
        return in_template_scope(
            templates_[candidate], own,
            [&]() -> std::optional<std::vector<TypeRef>> {
                auto flat = written_args(templates_[id], *args);
                return flat ? complete_args(templates_[id], std::move(*flat), {}) : std::nullopt;
            },
            names);
    };
    const bool same_count = templates_[id].params.size() == decl.params.size();
    if (templates_[id].specializations.empty()) {
        return same_count ? std::optional(id) : std::nullopt;
    }
    if (same_count && written(id) == invented(id)) {
        return id;
    }
    for (const std::uint32_t candidate : templates_[id].specializations) {
        if (templates_[candidate].params.size() == decl.params.size()) {
            const auto args = written(candidate);
            if (args && args == pattern_args(candidate, invented(candidate))) {
                return candidate;
            }
        }
    }
    return std::nullopt;
}

// =============================================================================
// Which one is used
// =============================================================================

std::optional<TemplateEngine::Source> TemplateEngine::choose(std::uint32_t id, const std::vector<TypeRef>& args,
                                                             SourceRange range) {
    const TemplateInfo& t = templates_[id];
    if (const auto written_out = t.specialized.find(args); written_out != t.specialized.end()) {
        return Source{written_out->second, {}};
    }
    std::vector<Source> fitting;
    for (const std::uint32_t specialization : std::vector(t.specializations)) {
        if (auto own = match(specialization, args, true)) {
            fitting.push_back(Source{specialization, std::move(*own)});
        }
    }
    if (fitting.empty()) {
        return Source{id, args};
    }
    for (Source& source : fitting) {
        const bool narrowest = std::ranges::all_of(
            fitting, [&](const Source& other) { return &other == &source || narrower(source.id, other.id); });
        if (narrowest) {
            return std::move(source);
        }
    }
    ctx_.report(DiagnosticFactory::ambiguous_call(range, display(t, args), ""));
    return std::nullopt;
}

std::optional<std::vector<TypeRef>> TemplateEngine::match(std::uint32_t id, const std::vector<TypeRef>& args,
                                                          bool constraints) {
    const TemplateInfo& t = templates_[id];
    const detail::Trial trial(ctx_.sink);
    TemplateMatcher matcher(ctx_, t);
    if (!matcher.instance(*t.pattern, args)) {
        return std::nullopt;
    }
    auto own = collect(t, matcher.bindings());
    // What the matcher does not look at, `typename T::type`, has to be right too.
    if (!own || pattern_args(id, *own) != args || (constraints && unsatisfied(t, *own, {}))) {
        return std::nullopt;
    }
    return own;
}

std::optional<std::vector<TypeRef>> TemplateEngine::pattern_args(std::uint32_t id, const std::vector<TypeRef>& own) {
    const TemplateInfo& t = templates_[id];
    const auto* const pattern = expanded(t, own, *t.pattern);
    if (pattern == nullptr) {
        return std::nullopt;
    }
    return in_template_scope(t, own, [&]() -> std::optional<std::vector<TypeRef>> {
        auto flat = written_args(templates_[t.primary], *pattern);
        return flat ? complete_args(templates_[t.primary], std::move(*flat), {}) : std::nullopt;
    });
}

const std::vector<TypeRef>& TemplateEngine::invented(std::uint32_t id) {
    TemplateInfo& t = templates_[id];
    for (std::size_t i = t.invented.size(); i < t.params.size(); ++i) {
        TypeRef arg = 0;
        if (value_type(t, i) != nullptr) {
            constexpr std::int64_t unlikely = 54'321;  // an array can have that size
            arg = ctx_.types.template_value(TypeTable::kInt, unlikely + static_cast<std::int64_t>(i));
        } else {
            RecordInfo info;
            info.name = t.params[i];
            info.own_name = t.params[i];
            info.library = true;
            info.complete = true;
            info.statics = ctx_.symbols.new_class_scope();
            arg = ctx_.types.add_record(std::move(info), 1);
        }
        t.invented.push_back(t.packs[i] ? ctx_.types.pack_of({arg}) : arg);
    }
    return t.invented;
}

bool TemplateEngine::narrower(std::uint32_t a, std::uint32_t b) {
    // `Box<T*>` is for less than `Box<T>`: this one takes any `T*`, and the other not any `T`.
    const auto takes = [&](std::uint32_t one, std::uint32_t other) {
        const detail::Trial trial(ctx_.sink);
        const auto args = pattern_args(other, invented(other));
        return args && match(one, *args, false).has_value();
    };
    const bool a_fits_b = takes(b, a);
    const bool b_fits_a = takes(a, b);
    if (a_fits_b != b_fits_a) {
        return a_fits_b;
    }
    return a_fits_b && is_constrained(templates_[a]) && !is_constrained(templates_[b]);
}

std::optional<std::vector<TypeRef>> TemplateEngine::parameter_types(const TemplateInfo& t,
                                                                    const std::vector<TypeRef>& args) {
    const ast::FunctionDecl* const decl = expanded(t, args, function_decl(t));
    if (decl == nullptr) {
        return std::nullopt;
    }
    return in_template_scope(t, args, [&]() -> std::optional<std::vector<TypeRef>> {
        std::vector<TypeRef> out;
        for (const ast::Param& param : decl->params) {
            const auto resolved = ctx_.type_resolver->resolve(param.type, param.declarator);
            if (!resolved || resolved->is_auto) {
                return std::nullopt;
            }
            out.push_back(ctx_.type_resolver->adjust_parameter(*resolved));
        }
        return out;
    });
}

bool TemplateEngine::accepts(std::uint32_t id, std::uint32_t other) {
    const TemplateInfo& from = templates_[other];
    const detail::Trial trial(ctx_.sink);
    const auto types = parameter_types(from, invented(other));
    if (!types) {
        return false;
    }
    const std::vector<ast::Param>& params = function_decl(from).params;
    const auto pack = static_cast<std::size_t>(std::ranges::find(params, true, &ast::Param::is_pack) - params.begin());
    TemplateMatcher matcher(ctx_, templates_[id]);
    return matcher.parameters(function_decl(templates_[id]).params, *types, pack);
}

bool TemplateEngine::template_more_specialized(std::uint32_t a, std::uint32_t b) {
    const bool a_fits_b = accepts(b, a);
    const bool b_fits_a = accepts(a, b);
    if (a_fits_b != b_fits_a) {
        return a_fits_b;
    }
    if (!a_fits_b) {
        return false;
    }
    // The same parameters: `const T&` is for less than `T&`, and this than `T&&`, which takes anything.
    const auto closeness = [](const ast::Param& param) {  // 0: not a reference
        const auto& parts = param.declarator.parts;
        if (parts.empty() || (parts.back().kind != ast::DeclaratorKind::Reference &&
                              parts.back().kind != ast::DeclaratorKind::RvalueReference)) {
            return 0;
        }
        const bool pointer = parts.size() > 1 && parts[parts.size() - 2].kind == ast::DeclaratorKind::Pointer;
        const bool is_const = pointer ? parts[parts.size() - 2].is_const : param.type.is_const;
        return (parts.back().kind == ast::DeclaratorKind::Reference ? 3 : 1) + (is_const ? 1 : 0);
    };
    const std::vector<ast::Param>& first = function_decl(templates_[a]).params;
    const std::vector<ast::Param>& second = function_decl(templates_[b]).params;
    bool a_closer = false;
    bool b_closer = false;
    for (std::size_t i = 0; i < std::min(first.size(), second.size()); ++i) {
        const int one = closeness(first[i]);
        const int other = closeness(second[i]);
        if (one != 0 && other != 0) {
            a_closer = a_closer || one > other;
            b_closer = b_closer || one < other;
        }
    }
    if (a_closer != b_closer) {
        return a_closer;
    }
    if (templates_[a].variadic() != templates_[b].variadic()) {
        return !templates_[a].variadic();
    }
    return is_constrained(templates_[a]) && !is_constrained(templates_[b]);
}

bool TemplateEngine::more_specialized(std::uint32_t a, std::uint32_t b) {
    const auto first = ctx_.functions[a].template_id;
    const auto second = ctx_.functions[b].template_id;
    return first && second && *first != *second && template_more_specialized(*first, *second);
}

// =============================================================================
// Variable templates
// =============================================================================

const Symbol* TemplateEngine::instantiate_variable(std::uint32_t id, const std::vector<TypeRef>& args,
                                                   SourceRange range) {
    TemplateInfo& t = templates_[id];
    if (const auto it = t.variables.find(args); it != t.variables.end()) {
        return &it->second;
    }
    const Nesting nesting(ctx_, 2);
    const auto source = choose(id, args, range);
    if (!source) {
        return nullptr;
    }
    const auto named = name_instance(t, args, range);
    if (!named) {
        return nullptr;
    }
    const std::string& name = *named;
    const TemplateInfo& from = templates_[source->id];
    const ast::DeclStmt* const decl = expanded(from, source->args, *from.variable);
    if (decl == nullptr) {
        return nullptr;
    }
    std::optional<LibraryScope> library;
    if (t.library) {
        library.emplace(ctx_, range, "std::" + name);
    }
    const std::size_t errors_before = ctx_.sink.dropped_errors();
    const Symbol made =
        in_template_scope(from, source->args, [&] { return ctx_.declarations->template_variable(*decl, name); });
    const Symbol* const instance = &t.variables.insert_or_assign(args, made).first->second;
    if (ctx_.sink.muted() && ctx_.sink.dropped_errors() != errors_before) {
        t.variables.erase(args);  // a trial: a real use says what is wrong
        return nullptr;
    }
    return instance;
}

// =============================================================================
// Deduction of classes
// =============================================================================

bool TemplateEngine::declare_guide(const ast::Stmt& guide, const std::vector<ast::TemplateParam>& params,
                                   SourceRange range) {
    const ast::FunctionDecl& decl = std::get<ast::FunctionDef>(guide.node).decl;
    const Symbol* const symbol = ctx_.symbols.lookup(decl.declarator.name);
    if (symbol == nullptr || symbol->kind != SymbolKind::Template || !templates_[symbol->templates.front()].is_class) {
        if (symbol == nullptr || symbol->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::unknown_type(decl.declarator.range, decl.declarator.name, std::nullopt));
        }
        return false;
    }
    TemplateInfo info;
    info.name = decl.declarator.name;
    set_parameters(info, params);
    info.inner = &guide;
    info.home = ctx_.symbols.lasting();
    info.library = ctx_.library_depth > 0;
    if (!collect_constraints(info, params, nullptr, decl.requires_clause.get(), range) || !check_packs(info)) {
        return false;
    }
    templates_[symbol->templates.front()].guides.push_back(static_cast<std::uint32_t>(templates_.size()));
    templates_.push_back(std::move(info));
    return true;
}

std::optional<TypeRef> TemplateEngine::guided(std::uint32_t id, const std::vector<const BExpr*>& args) {
    for (const std::uint32_t guide : std::vector(templates_[id].guides)) {
        const TemplateInfo& t = templates_[guide];
        const detail::Trial trial(ctx_.sink);
        const auto deduced = deduce_all(t, function_decl(t), {}, args);
        if (!deduced) {
            continue;
        }
        const std::vector<TypeRef>& own = *deduced;
        const auto params = parameter_types(t, own);
        if (!params || params->size() != args.size() || unsatisfied(t, own, {})) {
            continue;
        }
        const std::vector<TypeRef>& types = *params;
        bool fits = true;  // `Box(const char*) -> Box<std::string>` is not for a number
        for (std::size_t i = 0; fits && i < args.size(); ++i) {
            fits = ctx_.overloads->rank(*args[i], types[i]) < ConversionRank::Conversion;
        }
        const ast::FunctionDecl* const decl = fits ? expanded(t, own, function_decl(t)) : nullptr;
        if (decl == nullptr) {
            continue;
        }
        const auto named =
            in_template_scope(t, own, [&] { return ctx_.type_resolver->resolve(decl->return_type, decl->declarator); });
        if (named && ctx_.types.is_record(named->type)) {
            return named->type;
        }
    }
    return std::nullopt;
}

std::vector<ast::Param> TemplateEngine::aggregate_members(const ast::RecordDef& def) {
    std::vector<ast::Param> out;
    for (const ast::BaseSpec& base : def.bases) {
        ast::Param param;
        param.type = base.type;
        param.is_pack = !base.expands.empty();
        param.expands = base.expands;
        param.range = base.range;
        out.push_back(std::move(param));
    }
    for (const ast::FieldDecl& field : def.fields) {
        for (const ast::VarDeclarator& var : field.vars) {
            if (!field.type.is_static) {
                ast::Param param;
                param.type = field.type;
                param.declarator = var.declarator;
                param.range = var.range;
                out.push_back(std::move(param));
            }
        }
    }
    return out;
}

}  // namespace cppi::sema
