/// @file TemplateEngine.cpp
/// @brief Implementation of TemplateEngine.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/TemplateEngine.hpp"

#include "sema/DeclarationBinder.hpp"
#include "sema/ExpressionBinder.hpp"
#include "sema/LibraryScope.hpp"
#include "sema/Nesting.hpp"
#include "sema/OverloadResolver.hpp"
#include "sema/PendingBodies.hpp"
#include "sema/StatementBinder.hpp"
#include "sema/TemplateMatcher.hpp"
#include "sema/TypeResolver.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/Trial.hpp"

#include <algorithm>
#include <utility>

namespace cppi::sema {

using detail::DiagnosticFactory;

namespace {

/// The arguments of a call, as the deduction reads them.
std::vector<const BExpr*> pointers(const std::vector<BExprPtr>& args) {
    std::vector<const BExpr*> out;
    out.reserve(args.size());
    for (const auto& arg : args) {
        out.push_back(arg.get());
    }
    return out;
}

}  // namespace

// =============================================================================
// Parameters and arguments
// =============================================================================

void TemplateEngine::set_parameters(TemplateInfo& t, const std::vector<ast::TemplateParam>& params) {
    t.params.clear();
    t.defaults.clear();
    t.packs.clear();
    for (const ast::TemplateParam& param : params) {
        t.params.push_back(param.name);
        t.defaults.push_back(param.default_type ? &*param.default_type : nullptr);
        t.packs.push_back(param.is_pack);
    }
}

const ast::FunctionDecl& TemplateEngine::function_decl(const TemplateInfo& t) {
    return t.method != nullptr ? *t.method : std::get<ast::FunctionDef>(t.inner->node).decl;
}

Symbol TemplateEngine::argument_symbol(TypeRef arg) const {
    if (ctx_.types.kind(arg) != TypeKind::TemplateValue) {
        return ctx_.type_symbol(arg);
    }
    Symbol constant;  // a non-type parameter: `N` is a constant inside the template
    constant.kind = SymbolKind::Constant;
    constant.type = ctx_.types.info(arg).target;
    constant.value = ctx_.types.template_value_of(arg);
    return constant;
}

std::optional<TypeRef> TemplateEngine::template_arg(const TemplateInfo& t, std::size_t index, const ast::TypeDesc& desc,
                                                    const std::vector<TypeRef>& previous) {
    if (value_type(t, index) == nullptr) {
        if (desc.value) {
            ctx_.report(
                DiagnosticFactory::unsupported_syntax(desc.spec.range, "a value for a type template parameter"));
            return std::nullopt;
        }
        auto resolved = ctx_.type_resolver->resolve(desc);
        if (!resolved || resolved->is_auto) {
            return std::nullopt;
        }
        return resolved->is_const ? ctx_.types.const_of(resolved->type) : resolved->type;
    }
    // A value: the expression, or a name the parser read as a type (`N`, a constant).
    std::optional<std::int64_t> value;
    TypeRef type = TypeTable::kInt;
    if (const auto& expr = desc.value ? desc.value : desc.value_reading) {
        if (const auto bound = ctx_.expressions->to_rvalue(ctx_.expressions->bind(*expr))) {
            value = ctx_.constants.integer(*bound);
            type = bound->type;
        } else {
            return std::nullopt;
        }
    } else if (desc.spec.template_args.empty() && desc.declarator.parts.empty()) {
        // `N` (a non-type parameter or an enumerator) or `K` (a constexpr variable).
        const Symbol* symbol = ctx_.type_resolver->find(desc.spec, desc.spec.name, desc.spec.range);
        if (symbol != nullptr && symbol->kind == SymbolKind::Constant) {
            value = symbol->value;
        } else if (symbol != nullptr && symbol->kind == SymbolKind::Variable) {
            value = symbol->constant;
        } else if (symbol != nullptr && symbol->kind == SymbolKind::Poisoned) {
            return std::nullopt;
        } else {
            ctx_.report(DiagnosticFactory::unknown_identifier(desc.spec.range, desc.spec.name, std::nullopt));
            return std::nullopt;
        }
        type = symbol->type;
    }
    if (!value) {
        ctx_.report(DiagnosticFactory::not_constant(desc.spec.range));
        return std::nullopt;
    }
    return typed_value(t, index, type, *value, previous);
}

std::optional<TypeRef> TemplateEngine::typed_value(const TemplateInfo& t, std::size_t index, TypeRef type,
                                                   std::int64_t value, const std::vector<TypeRef>& previous) {
    const ast::TypeSpec* const spec = value_type(t, index);
    if (spec == nullptr) {
        return std::nullopt;
    }
    if (spec->name != "auto") {  // it can name the parameters before it: `template <class T, T V>`
        const auto declared = in_template_scope(t, previous, [&] { return ctx_.type_resolver->resolve_spec(*spec); });
        if (!declared) {
            return std::nullopt;
        }
        type = declared->type;
    }
    return ctx_.types.template_value(type, type == TypeTable::kBool ? static_cast<std::int64_t>(value != 0) : value);
}

std::optional<std::vector<TypeRef>> TemplateEngine::written_args(const TemplateInfo& t,
                                                                 const std::vector<ast::TypeDesc>& descs,
                                                                 std::vector<TypeRef> first) {
    const auto pack = static_cast<std::size_t>(std::ranges::find(t.packs, true) - t.packs.begin());
    std::vector<TypeRef> args = std::move(first);
    for (const ast::TypeDesc& desc : descs) {
        if (!desc.expands.empty()) {  // outside a template
            ctx_.report(DiagnosticFactory::nothing_to_expand(desc.spec.range));
            return std::nullopt;
        }
        const std::size_t index = std::min(args.size(), pack);
        const std::vector previous(args.begin(), args.begin() + static_cast<std::ptrdiff_t>(index));
        const auto arg = template_arg(t, index, desc, previous);
        if (!arg) {
            return std::nullopt;
        }
        args.push_back(*arg);
    }
    return args;
}

std::optional<std::vector<TypeRef>> TemplateEngine::explicit_args(const TemplateInfo& t,
                                                                  const std::vector<ast::TypeDesc>& descs,
                                                                  bool others) {
    if (descs.empty()) {
        return std::vector<TypeRef>{};
    }
    std::optional<detail::Trial> trial;
    if (others) {  // `twice<3>()` is for the one that takes a number
        trial.emplace(ctx_.sink);
    }
    return written_args(t, descs);
}

std::optional<std::vector<TypeRef>> TemplateEngine::complete_args(const TemplateInfo& t, std::vector<TypeRef> written,
                                                                  SourceRange range) {
    const auto pack = static_cast<std::size_t>(std::ranges::find(t.packs, true) - t.packs.begin());
    if (pack < t.packs.size() && written.size() > pack) {
        const auto first = written.begin() + static_cast<std::ptrdiff_t>(pack);
        const TypeRef rest = ctx_.types.pack_of(std::vector(first, written.end()));
        written.erase(first, written.end());
        written.push_back(rest);
    }
    while (written.size() < t.params.size()) {
        const auto fallback = default_arg(t, written, range);
        if (!fallback) {
            return std::nullopt;
        }
        written.push_back(*fallback);
    }
    return written.size() == t.params.size() ? std::optional(std::move(written)) : std::nullopt;
}

std::optional<std::vector<TypeRef>> TemplateEngine::collect(const TemplateInfo& t,
                                                            const TemplateMatcher::Bindings& found) {
    TypeTable& types = ctx_.types;
    std::vector<TypeRef> args;
    // A value has the type of its parameter, whatever the type of what said it: an array's size, another template.
    const auto fit = [&](std::size_t index, TypeRef arg) -> std::optional<TypeRef> {
        const bool is_value = types.kind(arg) == TypeKind::TemplateValue;
        if (is_value != (value_type(t, index) != nullptr)) {
            return std::nullopt;
        }
        return is_value ? typed_value(t, index, types.info(arg).target, types.template_value_of(arg), args)
                        : std::optional(arg);
    };
    const auto argument = [&](std::size_t index) -> std::optional<TypeRef> {
        const auto bound = found.find(t.params[index]);
        if (bound == found.end()) {
            const detail::Trial trial(ctx_.sink);  // a default without a meaning for these types: not a candidate
            return default_arg(t, args, {});
        }
        if (!t.packs[index]) {
            return fit(index, bound->second);
        }
        std::vector<TypeRef> elements;
        for (const TypeRef element : types.pack_elements(bound->second)) {
            const std::optional<TypeRef> fitted = fit(index, element);
            if (!fitted.has_value()) {
                return std::nullopt;
            }
            elements.push_back(*fitted);
        }
        return types.pack_of(elements);
    };
    for (std::size_t i = 0; i < t.params.size(); ++i) {
        const std::optional<TypeRef> arg = argument(i);
        if (!arg.has_value()) {
            return std::nullopt;
        }
        args.push_back(*arg);
    }
    return args;
}

std::string TemplateEngine::display(const TemplateInfo& t, const std::vector<TypeRef>& args) const {
    // `operator< <P, int>`, not `operator<<P, int>`, which reads as operator<<.
    std::string out = t.name + (t.name.ends_with('<') ? " <" : "<");
    bool first = true;
    for (const TypeRef arg : args) {
        const std::string name = ctx_.types.name(arg);
        if (!name.empty()) {  // a pack without elements
            out += (first ? "" : ", ") + name;
            first = false;
        }
    }
    return out + ">";
}

// =============================================================================
// Declarations
// =============================================================================

std::optional<std::pair<std::uint32_t, std::vector<TypeRef>>> TemplateEngine::origin(TypeRef type) const {
    if (auto it = origins_.find(type); it != origins_.end()) {
        return it->second;
    }
    return std::nullopt;
}

bool TemplateEngine::check_packs(const TemplateInfo& t) {
    if (!t.variadic() || t.library) {
        return true;
    }
    std::vector<TypeRef> one;  // an element in each: how many there are is not what it looks at
    one.reserve(t.packs.size());
    for (const bool pack : t.packs) {
        one.push_back(pack ? ctx_.types.pack_of({TypeTable::kInt}) : TypeTable::kInt);
    }
    const bool ok =
        t.method != nullptr ? expanded(t, one, *t.method) != nullptr : expanded(t, one, *t.inner) != nullptr;
    if (ok) {
        copies_.pop_back();
    }
    return ok;
}

bool TemplateEngine::declare(const ast::TemplateDecl& decl, SourceRange range, std::optional<std::uint32_t> member_of) {
    TemplateInfo info;
    info.member_of = member_of;
    set_parameters(info, decl.params);
    info.inner = decl.inner.get();
    const auto* const vars = std::get_if<ast::DeclStmt>(&decl.inner->node);
    if (const auto* fn = std::get_if<ast::FunctionDef>(&decl.inner->node)) {
        if (fn->decl.is_guide) {
            return declare_guide(*decl.inner, decl.params, range);
        }
        if (fn->decl.scope_class) {
            return decl.params.empty() ? specialize_member(decl, *fn->decl.scope_class)
                                       : define_outside(decl, *fn->decl.scope_class, fn->decl.declarator.name, range);
        }
        if (decl.params.empty()) {
            return specialize_function(fn->decl, range);
        }
        if (!fn->decl.scope.empty()) {
            return define_member(decl, fn->decl, range);
        }
        info.name = fn->decl.declarator.name;
    } else if (const auto* record = std::get_if<ast::RecordDef>(&decl.inner->node)) {
        if (record->arguments) {
            return specialize(ctx_.type_resolver->find(record->scope, nullptr, record->name, record->name_range), decl,
                              *record->arguments, record->name, record->name_range);
        }
        info.name = record->name;
        info.is_class = true;
    } else if (const auto* alias = std::get_if<ast::AliasDecl>(&decl.inner->node)) {
        info.name = alias->name;
        info.alias = &alias->type;
    } else if (const auto* concept_def = std::get_if<ast::ConceptDef>(&decl.inner->node)) {
        info.name = concept_def->name;
        info.is_concept = true;
        info.concept_expr = concept_def->constraint.get();
    } else if (vars != nullptr && vars->vars.size() == 1) {
        const ast::Declarator& declarator = vars->vars.front().declarator;
        if (declarator.scope_class) {
            return decl.params.empty() ? specialize_member(decl, *declarator.scope_class)
                                       : define_outside(decl, *declarator.scope_class, declarator.name, range);
        }
        if (declarator.arguments) {
            return specialize(ctx_.type_resolver->find(declarator.scope, nullptr, declarator.name, declarator.range),
                              decl, *declarator.arguments, declarator.name, declarator.range);
        }
        info.name = declarator.name;
        info.variable = vars;
    } else {
        ctx_.report(DiagnosticFactory::feature_not_implemented(range, Feature::Templates));
        return false;
    }
    info.home = ctx_.symbols.lasting();
    info.library = ctx_.library_depth > 0;
    const auto* fn_def = std::get_if<ast::FunctionDef>(&decl.inner->node);
    if (!collect_constraints(info, decl.params, decl.requires_clause.get(),
                             fn_def != nullptr ? fn_def->decl.requires_clause.get() : nullptr, range)) {
        return false;
    }

    // A friend is declared in a class, and belongs to the namespace.
    Scope& current = ctx_.symbols.current();
    Scope& scope = current.kind() == Scope::Kind::Class && !member_of ? ctx_.symbols.enclosing_namespace() : current;
    Symbol* existing = scope.find(info.name);
    if (fn_def != nullptr) {
        if (const auto known = find_function(existing, decl.signature)) {
            return declare_again(*known, decl, range);
        }
        info.signature = decl.signature;
    }
    if (existing != nullptr && existing->kind == SymbolKind::Template &&
        (!(info.is_class || is_function(info)) ||
         !(templates_[existing->templates.front()].is_class || is_function(templates_[existing->templates.front()])))) {
        ctx_.report(DiagnosticFactory::redefinition(range, info.name));
        return false;
    }
    // A function template may share its name with ordinary functions
    // (`void f(int); template <class T> void f(T);`): both are candidates.
    const bool joins_functions = existing != nullptr && existing->kind == SymbolKind::Functions && is_function(info);
    if (existing != nullptr && existing->kind != SymbolKind::Template && !joins_functions) {
        if (existing->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::redefinition(range, info.name));
        }
        return false;
    }
    if (existing != nullptr && info.is_class) {
        TemplateInfo& previous = templates_[existing->templates.front()];
        if (!previous.is_class || std::get<ast::RecordDef>(previous.inner->node).has_body) {
            ctx_.report(DiagnosticFactory::redefinition(range, info.name));
            return false;
        }
        previous.inner = info.inner;  // the definition after a forward declaration
        return check_packs(previous);
    }
    if (!check_packs(info)) {
        if (existing == nullptr) {
            Symbol wrong;
            wrong.kind = SymbolKind::Poisoned;
            scope.add(info.name, wrong);
        }
        return false;
    }
    templates_.push_back(std::move(info));
    const auto id = static_cast<std::uint32_t>(templates_.size() - 1);
    if (existing == nullptr) {
        Symbol t;
        t.kind = SymbolKind::Template;
        t.range = range;
        scope.add(templates_.back().name, t);
        existing = scope.find(templates_.back().name);
    }
    existing->templates.push_back(id);
    return true;
}

std::optional<std::uint32_t> TemplateEngine::find_function(const Symbol* symbol, const std::string& signature) const {
    if (symbol == nullptr || signature.empty()) {
        return std::nullopt;
    }
    const auto it = std::ranges::find(symbol->templates, signature,
                                      [&](std::uint32_t id) -> const std::string& { return templates_[id].signature; });
    return it == symbol->templates.end() ? std::nullopt : std::optional(*it);
}

bool TemplateEngine::declare_again(std::uint32_t id, const ast::TemplateDecl& decl, SourceRange range) {
    TemplateInfo& t = templates_[id];
    const ast::FunctionDecl& first = std::get<ast::FunctionDef>(t.inner->node).decl;
    const ast::FunctionDecl& fn = std::get<ast::FunctionDef>(decl.inner->node).decl;
    if (!fn.body || &fn == &first) {
        return true;
    }
    if (first.body || t.definition != nullptr) {
        ctx_.report(DiagnosticFactory::redefinition(range, t.name));
        return false;
    }
    t.definition = &fn;
    t.definition_home = ctx_.symbols.lasting();
    for (const ast::TemplateParam& param : decl.params) {
        t.definition_params.push_back(param.name);
    }
    const auto instances = t.functions;  // copy: binding may add more
    for (const auto& [args, function] : instances) {
        if (t.specialized.contains(args)) {
            continue;  // that one has its own code
        }
        defer_instance(id, args, function, nullptr);
        if (ctx_.called.contains(function)) {
            ctx_.bodies->use(function, fn.declarator.range);
        }
    }
    return true;
}

void TemplateEngine::befriend(std::uint32_t record, const ast::TemplateDecl& decl, SourceRange range) {
    const auto* const fn = std::get_if<ast::FunctionDef>(&decl.inner->node);
    const auto* const def = std::get_if<ast::RecordDef>(&decl.inner->node);
    if (fn == nullptr && def == nullptr) {
        ctx_.report(DiagnosticFactory::feature_not_implemented(range, Feature::Templates));
        return;
    }
    const auto find = [&]() -> std::optional<std::uint32_t> {
        if (fn != nullptr) {
            return find_function(ctx_.symbols.enclosing_namespace().find(fn->decl.declarator.name), decl.signature);
        }
        const Symbol* const symbol = ctx_.symbols.lookup(def->name);
        const bool names_class =
            symbol != nullptr && symbol->kind == SymbolKind::Template && templates_[symbol->templates.front()].is_class;
        if (names_class) {
            return symbol->templates.front();
        }
        const auto from = symbol != nullptr && symbol->kind == SymbolKind::Type ? origin(symbol->type) : std::nullopt;
        return from ? std::optional(from->first) : std::nullopt;  // the template of the class itself
    };
    auto id = find();
    if (!id || fn != nullptr) {
        if (!declare(decl, range)) {
            return;
        }
        id = find();
    }
    if (!id) {
        return;
    }
    TemplateInfo& t = templates_[*id];
    t.friend_of.push_back(record);
    for (const auto& [args, function] : t.functions) {
        ctx_.functions[function].friend_of.push_back(record);
    }
    for (const auto& [args, type] : t.classes) {
        ctx_.types.record(type).friend_of.push_back(record);
    }
}

void TemplateEngine::befriend_instance(std::uint32_t record, const ast::TypeSpec& spec) {
    auto named = named_instance(ctx_.type_resolver->find(spec, spec.name, spec.range), spec.template_args, spec.name,
                                spec.range);
    if (!named) {
        return;
    }
    TemplateInfo& t = templates_[named->id];
    auto args = complete_args(t, std::move(named->args), spec.range);
    if (!args) {
        ctx_.report(DiagnosticFactory::template_deduction(spec.range, spec.name));
    } else if (const auto instance = t.classes.find(*args); instance != t.classes.end()) {
        ctx_.types.record(instance->second).friend_of.push_back(record);
    } else {
        t.friend_instances.emplace_back(std::move(*args), record);
    }
}

// =============================================================================
// Instances
// =============================================================================

void TemplateEngine::defer_instance(std::uint32_t id, const std::vector<TypeRef>& args, std::uint32_t function,
                                    const ast::FunctionDecl* decl) {
    const TemplateInfo& t = templates_[id];
    const std::string entry = "std::" + display(t, args);
    if (t.definition == nullptr) {
        defer_body(function, decl, PendingBody{id, args, std::nullopt, entry});
        return;
    }
    const ast::FunctionDecl* const definition = expanded(t, args, *t.definition, t.definition_params);
    if (definition == nullptr) {
        return;
    }
    std::vector<ParamInfo>& params = ctx_.functions[function].params;
    for (std::size_t i = 0; i < params.size() && i < definition->params.size(); ++i) {
        params[i].name = definition->params[i].declarator.name;
    }
    defer_body(function, definition,
               PendingBody{id, args, std::nullopt, entry, t.definition_params, t.definition_home});
}

std::optional<std::uint32_t> TemplateEngine::instantiate_function(std::uint32_t id, const std::vector<TypeRef>& args,
                                                                  SourceRange range) {
    TemplateInfo& t = templates_[id];
    if (auto it = t.functions.find(args); it != t.functions.end()) {
        return it->second;
    }
    const Nesting nesting(ctx_);
    const auto named = name_instance(t, args, range);
    if (!named) {
        return std::nullopt;
    }
    const std::string& name = *named;
    const ast::FunctionDecl* const decl = expanded(t, args, function_decl(t));
    if (decl == nullptr) {
        return std::nullopt;
    }
    std::optional<LibraryScope> library;
    if (t.library) {
        library.emplace(ctx_, range, "std::" + name);
    }
    const bool has_body = decl->body || t.definition != nullptr;
    const std::size_t errors_before = ctx_.sink.dropped_errors();
    auto result = in_template_scope(t, args, [&] {
        return ctx_.declarations->instantiate_function(*decl, name, [&](std::uint32_t fid) {
            t.functions[args] = fid;
            ctx_.functions[fid].template_id = id;  // an ordinary function beats it on a tie
            ctx_.functions[fid].instance = true;
            ctx_.functions[fid].friend_of = t.friend_of;
        });
    });
    if (result && has_body) {
        defer_instance(id, args, *result, decl);
    }
    forget_if_failed(t.functions, args, errors_before);
    return result;
}

std::optional<TypeRef> TemplateEngine::instantiate_class(std::uint32_t id, const std::vector<TypeRef>& args,
                                                         SourceRange range) {
    TemplateInfo& t = templates_[id];
    if (auto it = t.classes.find(args); it != t.classes.end()) {
        return it->second;
    }
    const auto source = choose(id, args, range);
    if (!source) {
        return std::nullopt;
    }
    const TemplateInfo& from = templates_[source->id];
    if (!std::get<ast::RecordDef>(from.inner->node).has_body) {
        ctx_.report(DiagnosticFactory::unknown_type(range, display(t, args), std::nullopt));
        return std::nullopt;
    }
    const Nesting nesting(ctx_, 5);
    const auto named = name_instance(t, args, range);
    if (!named) {
        return std::nullopt;
    }
    const std::string& name = *named;
    const auto* const copy = expanded(from, source->args, std::get<ast::RecordDef>(from.inner->node));
    if (copy == nullptr) {
        return std::nullopt;
    }
    const ast::RecordDef& def = *copy;
    const bool written_out = from.pattern != nullptr && from.params.empty();  // `template <>`: an ordinary class
    std::optional<LibraryScope> library;
    if (t.library) {
        library.emplace(ctx_, range, "std::" + name);
    }
    std::uint32_t depth = 0;
    for (const TypeRef arg : args) {
        depth = std::max(depth, ctx_.types.info(arg).depth);
    }
    const std::size_t errors_before = ctx_.sink.dropped_errors();
    auto result = in_template_scope(from, source->args, [&]() -> std::optional<TypeRef> {
        RecordInfo info;
        info.name = t.member_of ? ctx_.types.record_at(*t.member_of).name + "::" + name : name;
        info.own_name = def.name;
        info.is_class = def.is_class;
        info.library = t.library;
        info.range = def.name_range;
        info.statics = ctx_.symbols.new_class_scope();
        info.enclosing = t.member_of;
        info.friend_of = t.friend_of;
        for (const auto& [instance, record] : t.friend_instances) {
            if (instance == args) {
                info.friend_of.push_back(record);
            }
        }
        const TypeRef type = ctx_.types.add_record(std::move(info), depth + 1);
        t.classes[args] = type;
        origins_[type] = {id, args};
        // The injected class name: inside the template, `Box` means this instance.
        ctx_.symbols.current().add(def.name, ctx_.type_symbol(type));
        // Member bodies are bound on first use ([temp.inst]).
        DeclarationBinder::Bodies deferred;
        auto* const outer = std::exchange(ctx_.declarations->deferred_bodies, written_out ? nullptr : &deferred);
        ctx_.declarations->bind_record(def);
        ctx_.declarations->deferred_bodies = outer;
        for (const auto& [function, member] : deferred) {
            defer_body(function, member, PendingBody{source->id, source->args, type, "std::" + name});
        }
        for (const ast::TemplateDecl* const member : std::vector(from.outside)) {
            define_in_instance(source->id, source->args, type, *member);
        }
        return type;
    });
    forget_if_failed(t.classes, args, errors_before);
    if (result && depth > kDeepType && ctx_.types.cells(*result) > kMaxDeepCells) {
        give_up(t, range);
    }
    return result;
}

bool TemplateEngine::is_library_template(std::uint32_t id, std::string_view name) const {
    return id < templates_.size() && templates_[id].library && templates_[id].name == name;
}

std::optional<TypeRef> TemplateEngine::instantiate_library(std::string_view name, const std::vector<TypeRef>& args,
                                                           SourceRange range) {
    Symbol* symbol = ctx_.symbols.lookup_qualified({"std"}, std::string(name));
    if (symbol == nullptr || symbol->kind != SymbolKind::Template || symbol->templates.empty() ||
        !is_library_template(symbol->templates.front(), name) || !templates_[symbol->templates.front()].is_class) {
        return std::nullopt;
    }
    return instantiate_class(symbol->templates.front(), args, range);
}

void TemplateEngine::defer_body(std::uint32_t function, const ast::FunctionDecl* decl, PendingBody pending) {
    ctx_.functions[function].instance = true;
    ctx_.functions[function].return_pending = DeclarationBinder::deduces_return(*decl);
    ctx_.bodies->defer(function, [this, function, decl, body = std::move(pending)](const PendingBodies::Site& site) {
        const TemplateInfo& t = templates_[body.template_id];
        std::optional<LibraryScope> library;
        if (t.library) {
            library.emplace(ctx_, site.range, site.library_entry.empty() ? body.library_entry : site.library_entry,
                            site.user);
        }
        in_template_scope(
            t, body.args,
            [&] {
                if (body.type) {
                    // The injected class name, as when the class was instantiated.
                    ctx_.symbols.current().add(std::get<ast::RecordDef>(t.inner->node).name,
                                               ctx_.type_symbol(*body.type));
                }
                ctx_.declarations->define_body(function, decl);
                return true;
            },
            body.names, body.home);
    });
}

std::optional<std::string> TemplateEngine::name_instance(const TemplateInfo& t, const std::vector<TypeRef>& args,
                                                         SourceRange range) {
    // A little more for the library: what it uses inside (a pointer to the element, its iterators) is not the
    // player's doing, and the one that never stops is the player's template.
    const std::uint32_t most = kMaxTypeDepth + (t.library ? 8 : 0);
    const bool deep = std::ranges::any_of(args, [&](TypeRef arg) { return ctx_.types.info(arg).depth > most; });
    if (!deep && ctx_.nesting <= Nesting::kMax && ++instances_ <= kMaxInstances) {
        std::string name = display(t, without_defaults(t, args));
        if (name.size() <= kMaxName && !ctx_.gave_up()) {
            return name;
        }
    }
    give_up(t, range);
    return std::nullopt;
}

std::vector<TypeRef> TemplateEngine::without_defaults(const TemplateInfo& t, std::vector<TypeRef> args) {
    const detail::Trial trial(ctx_.sink);
    while (!args.empty() && args.size() <= t.defaults.size() && t.defaults[args.size() - 1] != nullptr) {
        const TypeRef last = args.back();
        args.pop_back();
        if (default_arg(t, args, {}) != std::optional(last)) {
            args.push_back(last);
            break;
        }
    }
    return args;
}

void TemplateEngine::give_up(const TemplateInfo& t, SourceRange range) const {
    ctx_.give_up(range, ctx_.player_function(), t.library ? "std::" + t.name : t.name);
}

std::optional<TypeRef> TemplateEngine::instantiate_type(const ast::TypeSpec& spec) {
    return instantiate_named(ctx_.type_resolver->find(spec, spec.name, spec.range), spec.template_args, spec.name,
                             spec.range);
}

std::optional<TypeRef> TemplateEngine::call_result(TypeRef callable, TypeRef argument, SourceRange range) {
    const TypeTable& types = ctx_.types;
    if (types.is_function_pointer(callable)) {
        return types.signature(types.info(callable).target).first;
    }
    if (!types.is_record(callable)) {
        ctx_.report(DiagnosticFactory::not_callable(range, types.name(callable)));
        return std::nullopt;
    }
    BExpr probe;
    probe.type = argument;
    probe.lvalue = true;
    probe.node = BLoad{};
    std::vector<BExprPtr> args;
    args.push_back(std::make_unique<BExpr>(std::move(probe)));
    const std::uint32_t record = types.info(callable).decl;
    std::vector<Callee> candidates;
    if (const auto it = types.record_at(record).methods.find("operator()");
        it != types.record_at(record).methods.end()) {
        for (const std::uint32_t id : it->second) {
            candidates.push_back(Callee{false, id});
        }
    }
    for (const Callee& c : member_candidates(record, "operator()", {}, args, range)) {
        candidates.push_back(c);
    }
    auto chosen = ctx_.overloads->resolve("operator()", candidates, args, range);
    if (!chosen) {
        return std::nullopt;
    }
    ctx_.bodies->deduce(chosen->id, range);
    return ctx_.functions[chosen->id].return_type;
}

std::optional<TemplateEngine::Source> TemplateEngine::named_instance(Symbol* symbol,
                                                                     const std::vector<ast::TypeDesc>& descs,
                                                                     const std::string& name, SourceRange range) {
    ctx_.allow_library_name(symbol, range, name);
    std::optional<std::uint32_t> template_id;
    if (symbol != nullptr && symbol->kind == SymbolKind::Template &&
        (templates_[symbol->templates.front()].is_class || templates_[symbol->templates.front()].alias != nullptr)) {
        template_id = symbol->templates.front();
    } else if (symbol != nullptr && symbol->kind == SymbolKind::Type) {
        // Inside a class template, its name refers to the current instance:
        // `Box<T>` names the template again.
        if (auto from = origin(symbol->type)) {
            template_id = from->first;
        }
    }
    if (!template_id) {
        if (symbol == nullptr || symbol->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::unknown_type(range, name, std::nullopt));
        }
        return std::nullopt;
    }
    auto args = written_args(templates_[*template_id], descs);
    return args ? std::optional(Source{*template_id, std::move(*args)}) : std::nullopt;
}

std::optional<TypeRef> TemplateEngine::instantiate_named(Symbol* symbol, const std::vector<ast::TypeDesc>& descs,
                                                         const std::string& name, SourceRange range) {
    auto named = named_instance(symbol, descs, name, range);
    if (!named) {
        return std::nullopt;
    }
    auto& [id, args] = *named;
    // `__call_result<F, A>` names what calling an `F` with an `A` returns (the prelude has no decltype).
    if (is_library_template(id, "__call_result") && args.size() == 2) {
        return call_result(ctx_.types.plain(args[0]), ctx_.types.plain(args[1]), range);
    }
    if (is_library_template(id, "__underlying") && args.size() == 1) {
        return ctx_.types.value_type(ctx_.types.plain(args.front()));
    }
    // `__common<A, B>` names the type of `A() + B()`, two numbers.
    if (is_library_template(id, "__common") && args.size() == 2) {
        return ctx_.conversions.common_arithmetic(ctx_.types.plain(args[0]), ctx_.types.plain(args[1]));
    }
    // `std::function<int(int)>` is the prelude's __function<int, int>: the
    // function type's result and parameters as arguments.
    if (is_library_template(id, "function") && args.size() == 1 && ctx_.types.is_function(args.front())) {
        const auto signature = ctx_.types.signature(args.front());  // copy: instantiating adds types
        const Symbol* inner = ctx_.symbols.lookup_qualified({"std"}, "__function");
        if (inner == nullptr || inner->kind != SymbolKind::Template) {
            return std::nullopt;
        }
        id = inner->templates.front();
        args = {signature.first};
        args.insert(args.end(), signature.second.begin(), signature.second.end());
    }
    const std::size_t errors = ctx_.sink.errors();
    const auto all = complete_args(templates_[id], std::move(args), range);
    if (!all) {
        if (ctx_.sink.errors() == errors) {  // otherwise, a default argument has said what is wrong
            ctx_.report(DiagnosticFactory::template_deduction(range, name));
        }
        return std::nullopt;
    }
    if (auto why = unsatisfied(templates_[id], *all, range)) {
        ctx_.report(DiagnosticFactory::constraints_not_satisfied(range, name, why));
        return std::nullopt;
    }
    return templates_[id].alias != nullptr ? instantiate_alias(id, *all, range) : instantiate_class(id, *all, range);
}

std::optional<TypeRef> TemplateEngine::instantiate_alias(std::uint32_t id, const std::vector<TypeRef>& args,
                                                         SourceRange range) {
    TemplateInfo& t = templates_[id];
    if (const auto it = t.classes.find(args); it != t.classes.end()) {
        return it->second;
    }
    const Nesting nesting(ctx_);
    std::optional<LibraryScope> library;
    if (t.library) {
        library.emplace(ctx_, range);
    }
    const ast::TypeDesc* const alias = expanded(t, args, *t.alias);
    if (alias == nullptr) {
        return std::nullopt;
    }
    const auto named = in_template_scope(t, args, [&] { return ctx_.type_resolver->resolve(*alias); });
    if (!named || named->is_auto) {
        return std::nullopt;
    }
    const TypeRef type = named->is_const ? ctx_.types.const_of(named->type) : named->type;
    t.classes[args] = type;
    return type;
}

// =============================================================================
// Deduction
// =============================================================================

std::optional<TypeRef> TemplateEngine::default_arg(const TemplateInfo& t, const std::vector<TypeRef>& previous,
                                                   SourceRange range) {
    const std::size_t i = previous.size();
    if (i < t.packs.size() && t.packs[i]) {
        return ctx_.types.pack_of({});
    }
    if (i >= t.defaults.size() || t.defaults[i] == nullptr) {
        return std::nullopt;
    }
    std::optional<LibraryScope> library;
    if (t.library) {
        library.emplace(ctx_, range, "std::" + t.name);
    }
    // Resolved where the template was declared, after the parameters before it.
    const ast::TypeDesc* const desc = expanded(t, previous, *t.defaults[i]);
    return desc == nullptr ? std::nullopt
                           : in_template_scope(t, previous, [&] { return template_arg(t, i, *desc, previous); });
}

bool TemplateEngine::lacks_arguments(const ast::TypeSpec& spec) {
    if (!spec.template_args.empty() || spec.empty_args || spec.name.empty() || spec.scope_class) {
        return false;
    }
    const Symbol* symbol =
        spec.scope.empty() ? ctx_.symbols.lookup(spec.name) : ctx_.symbols.lookup_qualified(spec.scope, spec.name);
    return symbol != nullptr && symbol->kind == SymbolKind::Template && templates_[symbol->templates.front()].is_class;
}

std::optional<TypeRef> TemplateEngine::deduce_class(const ast::TypeSpec& spec, const std::vector<BExprPtr>& args,
                                                    bool braced) {
    const Symbol* symbol =
        spec.scope.empty() ? ctx_.symbols.lookup(spec.name) : ctx_.symbols.lookup_qualified(spec.scope, spec.name);
    const std::uint32_t id = symbol->templates.front();
    if (!ctx_.allow_library_name(symbol, spec.range, spec.name)) {
        return std::nullopt;
    }
    const TemplateInfo& t = templates_[id];
    const auto& def = std::get<ast::RecordDef>(t.inner->node);
    // `std::pair b = a;` copies `a`.
    if (args.size() == 1 && args.front()->braced == nullptr) {
        if (const auto from = origin(args.front()->type); from && from->first == id) {
            return args.front()->type;
        }
    }
    // Only the types count. For the constructors, an array is first a pointer, as when it is passed by value.
    std::vector<BExpr> operands(args.size());
    std::vector<BExpr> whole(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        whole[i].type = args[i]->type;
        whole[i].lvalue = args[i]->lvalue;
        whole[i].expiring = args[i]->expiring;
        whole[i].is_const = args[i]->is_const;
        const bool array = ctx_.types.is_array(args[i]->type);
        operands[i].type =
            array ? ctx_.types.pointer_to(ctx_.types.info(args[i]->type).target, args[i]->is_const) : args[i]->type;
        operands[i].lvalue = args[i]->lvalue && !array;
        operands[i].expiring = args[i]->expiring;
        operands[i].is_const = args[i]->is_const && !array;
    }
    const auto pointers = [](const std::vector<BExpr>& all) {
        std::vector<const BExpr*> out;
        out.reserve(all.size());
        for (const BExpr& operand : all) {
            out.push_back(&operand);
        }
        return out;
    };
    const bool alike = !operands.empty() && std::ranges::all_of(operands, [&](const BExpr& operand) {
        return operand.type == operands.front().type;
    });
    const auto instance = [&](const std::vector<const BExpr*>& given,
                              bool takes_list) -> std::optional<std::vector<TypeRef>> {
        for (const ast::FunctionDecl& method : def.methods) {
            const auto named = std::min(given.size(), method.params.size());
            const bool enough =
                (given.size() == named || std::ranges::any_of(method.params, &ast::Param::is_pack)) &&
                std::all_of(method.params.begin() + static_cast<std::ptrdiff_t>(named), method.params.end(),
                            [](const ast::Param& p) { return p.default_value != nullptr || p.is_pack; });
            if (method.declarator.name != def.name || !enough ||
                (takes_list && method.params.front().type.name != "initializer_list")) {
                continue;
            }
            if (auto found = deduce_all(t, method, {}, given)) {
                return found;
            }
        }
        return std::nullopt;
    };
    const auto arguments = [&]() -> std::optional<std::vector<TypeRef>> {
        if (braced && alike) {
            // `std::vector v{1, 2, 3};`: a constructor that takes a std::initializer_list comes first.
            if (const auto list = instantiate_library("initializer_list", {operands.front().type}, spec.range)) {
                BExpr elements;
                elements.type = *list;
                if (auto found = instance({&elements}, true)) {
                    return found;
                }
            }
            if (is_library_template(id, "array")) {
                const auto count = static_cast<std::int64_t>(operands.size());
                return std::vector{operands.front().type, ctx_.types.template_value(TypeTable::kInt, count)};
            }
        }
        const std::vector<const BExpr*> given = pointers(operands);
        if (auto found = instance(given, false)) {
            return found;
        }
        if (auto found = instance(pointers(whole), false)) {  // `Few(T (&all)[N])`
            return found;
        }
        // An aggregate (C++20): its bases and members, in order.
        const bool aggregate = ctx_.options.standard >= Standard::Cpp20 && def.method_templates.empty() &&
                               std::ranges::none_of(def.methods, &ast::FunctionDecl::is_constructor);
        if (!aggregate) {
            return std::nullopt;
        }
        ast::FunctionDecl maker;
        maker.params = aggregate_members(def);
        return deduce_all(t, maker, {}, given);
    };
    if (!t.guides.empty()) {
        if (const auto type = guided(id, pointers(whole))) {
            return type;
        }
    }
    const auto found = arguments();
    if (!found) {
        ctx_.report(DiagnosticFactory::template_deduction(spec.range, t.name));
        return std::nullopt;
    }
    return instantiate_class(id, *found, spec.range);
}

std::optional<std::vector<TypeRef>> TemplateEngine::deduce_all(const TemplateInfo& t, const ast::FunctionDecl& decl,
                                                               const std::vector<TypeRef>& explicit_args,
                                                               const std::vector<const BExpr*>& args) {
    TemplateMatcher matcher(ctx_, t);
    if (!matcher.give(explicit_args) || !matcher.call(decl.params, args)) {
        return std::nullopt;
    }
    return collect(t, matcher.bindings());
}

// =============================================================================
// Members defined outside their class
// =============================================================================

bool TemplateEngine::define_outside(const ast::TemplateDecl& decl, const ast::TypeSpec& owner,
                                    const std::string& member, SourceRange range) {
    const Symbol* const symbol = ctx_.type_resolver->find(owner, owner.name, owner.range);
    const bool of_class =
        symbol != nullptr && symbol->kind == SymbolKind::Template && templates_[symbol->templates.front()].is_class;
    const auto owned = of_class ? owner_template(symbol->templates.front(), decl, owner) : std::nullopt;
    if (!owned) {
        if (symbol == nullptr || symbol->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::unknown_type(owner.range, owner.name, std::nullopt));
        }
        return false;
    }
    const std::uint32_t id = *owned;
    TemplateInfo& t = templates_[id];
    const auto& def = std::get<ast::RecordDef>(t.inner->node);
    const auto* const fn = std::get_if<ast::FunctionDef>(&decl.inner->node);
    const bool inner_class = fn != nullptr && fn->decl.scope.size() > 1;  // `List<T>::Node::show`
    const bool declared =
        fn != nullptr ? std::ranges::any_of(def.methods, [&](const auto& m) { return m.declarator.name == member; })
                      : std::ranges::any_of(def.fields, [&](const ast::FieldDecl& field) {
                            return std::ranges::any_of(field.vars,
                                                       [&](const auto& var) { return var.declarator.name == member; });
                        });
    if (!declared && !inner_class) {
        ctx_.report(DiagnosticFactory::no_member(range, t.name, member, std::nullopt));
        return false;
    }
    t.outside.push_back(&decl);
    const auto instances = templates_[t.pattern != nullptr ? t.primary : id].classes;  // copy: binding may add more
    for (const auto& [args, type] : instances) {
        const auto source = choose(t.pattern != nullptr ? t.primary : id, args, range);
        if (source && source->id == id) {
            define_in_instance(id, source->args, type, decl);
        }
    }
    return true;
}

void TemplateEngine::define_in_instance(std::uint32_t id, const std::vector<TypeRef>& args, TypeRef type,
                                        const ast::TemplateDecl& decl) {
    const TemplateInfo& t = templates_[id];
    std::vector<std::string> names;  // `template <class U> U Box<U>::get()`: as the definition calls them
    names.reserve(decl.params.size());
    for (const ast::TemplateParam& param : decl.params) {
        names.push_back(param.name);
    }
    const ast::Stmt* const inner = expanded(t, args, *decl.inner, names);
    if (inner == nullptr) {
        return;
    }
    const auto* const fn = std::get_if<ast::FunctionDef>(&inner->node);
    const auto function = in_template_scope(
        t, args,
        [&]() -> std::optional<std::uint32_t> {
            ctx_.symbols.current().add(t.name, ctx_.type_symbol(type));
            const std::uint32_t record = ctx_.types.info(type).decl;
            if (fn == nullptr) {
                const auto& variable = std::get<ast::DeclStmt>(inner->node);
                ctx_.declarations->define_template_static(record, variable.type, variable.vars.front());
                return std::nullopt;
            }
            const auto owner = fn->decl.scope.size() == 1
                                   ? std::optional(record)
                                   : ctx_.type_resolver->find_class(fn->decl.scope, fn->decl.scope_class.get(),
                                                                    fn->decl.declarator.range);
            const auto known = owner ? ctx_.declarations->find_declared(*owner, fn->decl, false) : std::nullopt;
            const bool specialized = known && !ctx_.functions[*known].instance && ctx_.functions[*known].defined;
            return known && !specialized ? ctx_.declarations->find_declared(*owner, fn->decl) : std::nullopt;
        },
        names);
    const bool has_body = function && (fn->decl.body || (fn->decl.is_defaulted &&  // or the compiler writes it now
                                                         !ctx_.declarations->define_default(*function)));
    if (!has_body) {
        return;
    }
    defer_body(*function, &fn->decl, PendingBody{id, args, type, {}, std::move(names)});
    if (ctx_.functions[*function].is_virtual || ctx_.called.contains(*function)) {
        ctx_.bodies->use(*function, fn->decl.declarator.range);
    }
}

bool TemplateEngine::define_member(const ast::TemplateDecl& decl, const ast::FunctionDecl& fn, SourceRange range) {
    // `template <class T> T Box::get(T x) { ... }`: the body of a member template declared in the class.
    const Symbol* scope = fn.scope.size() == 1 ? ctx_.symbols.lookup(fn.scope.front()) : nullptr;
    if (scope == nullptr || scope->kind != SymbolKind::Type || !ctx_.types.is_record(scope->type)) {
        ctx_.report(DiagnosticFactory::unknown_type(range, fn.scope.empty() ? fn.declarator.name : fn.scope.front(),
                                                    std::nullopt));
        return false;
    }
    const std::uint32_t record = ctx_.types.info(scope->type).decl;
    const RecordInfo& info = ctx_.types.record_at(record);
    if (auto it = info.method_templates.find(fn.declarator.name); it != info.method_templates.end()) {
        for (const std::uint32_t id : it->second) {
            TemplateInfo& t = templates_[id];
            if (t.method->body == nullptr && t.params.size() == decl.params.size() &&
                t.method->params.size() == fn.params.size() && t.functions.empty()) {
                t.method = &fn;
                set_parameters(t, decl.params);
                return check_packs(t);
            }
        }
    }
    ctx_.report(DiagnosticFactory::no_member(fn.declarator.range, info.name, fn.declarator.name, std::nullopt));
    return false;
}

void TemplateEngine::declare_generic_lambda(std::uint32_t record, const ast::FunctionDecl& decl, std::size_t autos,
                                            std::vector<Scope*> home, bool is_const, bool deduce_return) {
    TemplateInfo info;
    info.name = "operator()";
    set_parameters(info, decl.template_params);  // `[]<class T>(T a, auto b)`: T first
    if (!collect_constraints(info, decl.template_params, nullptr, decl.requires_clause.get(), decl.declarator.range)) {
        return;
    }
    info.lambda_autos = autos;
    for (std::size_t i = 0; i < autos; ++i) {
        info.params.push_back("auto#" + std::to_string(i));
        info.defaults.push_back(nullptr);
        info.packs.push_back(false);
    }
    info.method = &decl;
    info.record = record;
    info.home = std::move(home);
    info.library = ctx_.library_depth > 0;
    info.generic_lambda = true;
    std::size_t next_auto = decl.template_params.size();
    for (const auto& p : decl.params) {
        if (p.type.name != "auto") {
            continue;
        }
        info.packs[next_auto] = p.is_pack;  // `auto... xs`
        if (p.type.auto_constraint) {       // `[](std::integral auto x)`
            if (!find_concept(p.type.auto_constraint->scope, p.type.auto_constraint->name)) {
                ctx_.report(DiagnosticFactory::unknown_type(p.range, p.type.auto_constraint->name, std::nullopt));
                return;
            }
            info.constrained.emplace_back(next_auto, p.type.auto_constraint.get());
        }
        ++next_auto;
    }
    info.lambda_const = is_const;
    info.lambda_deduce = deduce_return;
    if (!check_packs(info)) {
        return;
    }
    templates_.push_back(std::move(info));
    const auto id = static_cast<std::uint32_t>(templates_.size() - 1);
    ctx_.types.record_at(record).method_templates["operator()"].push_back(id);
}

void TemplateEngine::declare_member(std::uint32_t record, const ast::MethodTemplate& method) {
    TemplateInfo info;
    info.name = method.decl.declarator.name;
    set_parameters(info, method.params);
    info.method = &method.decl;
    info.record = record;
    if (!collect_constraints(info, method.params, method.requires_clause.get(), method.decl.requires_clause.get(),
                             method.decl.declarator.range)) {
        return;
    }
    info.home = ctx_.symbols.lasting();
    info.library = ctx_.library_depth > 0;
    if (!check_packs(info)) {
        return;
    }
    templates_.push_back(std::move(info));
    const auto id = static_cast<std::uint32_t>(templates_.size() - 1);
    // Constructor templates share one key, whatever the class (instances are named after it).
    const std::string key = method.decl.is_constructor ? std::string(kConstructorKey) : templates_.back().name;
    ctx_.types.record_at(record).method_templates[key].push_back(id);
    if (method.decl.is_constructor) {
        ctx_.types.record_at(record).user_constructors = true;
    }
}

std::vector<Callee> TemplateEngine::constructor_candidates(std::uint32_t record, const std::vector<BExprPtr>& args,
                                                           SourceRange range) {
    return constructor_candidates(record, pointers(args), range);
}

std::vector<Callee> TemplateEngine::constructor_candidates(std::uint32_t record, const std::vector<const BExpr*>& args,
                                                           SourceRange range) {
    std::vector<Callee> out;
    const RecordInfo& info = ctx_.types.record_at(record);
    const auto it = info.method_templates.find(kConstructorKey);
    if (it == info.method_templates.end()) {
        return out;
    }
    if (args.size() == 1 && ctx_.types.is_record(args.front()->type) &&
        (args.front()->type == ctx_.types.record_type(record) ||
         ctx_.hierarchy.find_base(ctx_.types.info(args.front()->type).decl, record).has_value())) {
        return out;  // copying: the class's own copy constructor
    }
    const std::vector<std::uint32_t> candidates = it->second;  // copy: instantiating may add templates
    for (const std::uint32_t id : candidates) {
        const ast::FunctionDecl& decl = *templates_[id].method;
        auto type_args = deduce_all(templates_[id], decl, {}, args);
        if (!type_args || unsatisfied(templates_[id], *type_args, range)) {
            continue;
        }
        const bool others = candidates.size() + info.constructors.size() > 1;
        if (auto fid = as_candidate(others, [&] { return instantiate_method(id, *type_args, range); })) {
            out.push_back(Callee{false, *fid});
        }
    }
    return out;
}

const std::vector<std::uint32_t>* TemplateEngine::member_templates(std::uint32_t record, std::string_view name) const {
    const RecordInfo& info = ctx_.types.record_at(record);
    if (auto it = info.method_templates.find(name); it != info.method_templates.end()) {
        return &it->second;
    }
    if (info.methods.find(name) != info.methods.end()) {
        return nullptr;  // hidden by an ordinary member function of the same name
    }
    for (const BaseInfo& base : info.bases) {
        if (const auto* found = member_templates(base.record, name)) {
            return found;
        }
    }
    return nullptr;
}

std::string_view TemplateEngine::library_class_name(TypeRef type) const {
    const auto from = origin(type);
    if (!from || !templates_[from->first].library) {
        return {};
    }
    return templates_[from->first].name;
}

bool TemplateEngine::has_member_template(std::uint32_t record, std::string_view name) const {
    return member_templates(record, name) != nullptr;
}

/// One that cannot be declared for the arguments, `auto f(const C& c) -> decltype(c.size())`, is not a
/// candidate ([temp.deduct]): without an error if there are others, as the one of the only one says more.
template <class F>
std::optional<std::uint32_t> TemplateEngine::as_candidate(bool others, F instantiate) {
    if (!others) {
        return instantiate();
    }
    const detail::Trial trial(ctx_.sink);
    return instantiate();
}

std::vector<Callee> TemplateEngine::function_candidates(const Symbol& symbol, const std::vector<const BExpr*>& args,
                                                        SourceRange range) {
    std::vector<Callee> out;
    const std::vector<std::uint32_t> ids = symbol.templates;  // copy: instantiating may add templates
    for (const std::uint32_t id : ids) {
        if (!is_function(templates_[id])) {
            continue;
        }
        const ast::FunctionDecl& decl = function_decl(templates_[id]);
        auto type_args = deduce_all(templates_[id], decl, {}, args);
        if (!type_args || unsatisfied(templates_[id], *type_args, range)) {
            continue;
        }
        const bool others = ids.size() + symbol.functions.size() > 1;
        if (auto fid = as_candidate(others, [&] { return instantiate_function(id, *type_args, range); })) {
            out.push_back(Callee{false, *fid});
        }
    }
    return out;
}

bool TemplateEngine::function_templates_only(const Symbol& symbol) const {
    return std::ranges::all_of(symbol.templates, [&](std::uint32_t id) { return is_function(templates_[id]); });
}

std::vector<Callee> TemplateEngine::member_candidates(std::uint32_t record, const std::string& name,
                                                      const std::vector<ast::TypeDesc>& explicit_descs,
                                                      const std::vector<BExprPtr>& args, SourceRange range) {
    return member_candidates(record, name, explicit_descs, pointers(args), range);
}

std::vector<Callee> TemplateEngine::member_candidates(std::uint32_t record, const std::string& name,
                                                      const std::vector<ast::TypeDesc>& explicit_descs,
                                                      const std::vector<const BExpr*>& args, SourceRange range) {
    std::vector<Callee> out;
    const auto* ids = member_templates(record, name);
    if (ids == nullptr) {
        return out;
    }
    const std::vector<std::uint32_t> candidates = *ids;  // copy: instantiating may add templates
    const bool others = candidates.size() > 1 || ctx_.types.record_at(record).methods.contains(name);
    for (const std::uint32_t id : candidates) {
        const ast::FunctionDecl& decl = *templates_[id].method;
        const auto written = explicit_args(templates_[id], explicit_descs, candidates.size() > 1);
        auto type_args = written ? deduce_all(templates_[id], decl, *written, args) : std::nullopt;
        if (!type_args || unsatisfied(templates_[id], *type_args, range)) {
            continue;
        }
        if (auto fid = as_candidate(others, [&] { return instantiate_method(id, *type_args, range); })) {
            out.push_back(Callee{false, *fid});
        }
    }
    return out;
}

std::optional<std::uint32_t> TemplateEngine::instantiate_method(std::uint32_t id, const std::vector<TypeRef>& args,
                                                                SourceRange range) {
    TemplateInfo& t = templates_[id];
    if (auto it = t.functions.find(args); it != t.functions.end()) {
        return it->second;
    }
    const Nesting nesting(ctx_);
    const ast::FunctionDecl* const method = name_instance(t, args, range) ? expanded(t, args, *t.method) : nullptr;
    if (method == nullptr) {
        return std::nullopt;
    }
    std::optional<LibraryScope> library;
    if (t.library) {
        library.emplace(ctx_, range);
    }
    const std::uint32_t record = t.record.value_or(0);
    std::vector<TypeRef> autos;
    for (std::size_t i = args.size() - t.lambda_autos; i < args.size(); ++i) {
        const auto elements = ctx_.types.is_pack(args[i]) ? ctx_.types.pack_elements(args[i]) : std::vector{args[i]};
        autos.insert(autos.end(), elements.begin(), elements.end());
    }
    DeclarationBinder::GenericLambda lambda{&autos, t.lambda_const, t.lambda_deduce};
    const std::size_t errors_before = ctx_.sink.dropped_errors();
    auto result = in_template_scope(t, args, [&] {
        return ctx_.declarations->instantiate_method(
            record, *method,
            t.generic_lambda ? ctx_.types.record_at(record).name
                             : ctx_.types.record_at(record).name + "::" + display(t, args),
            [&](std::uint32_t fid) {
                t.functions[args] = fid;
                ctx_.functions[fid].instance = true;
                ctx_.functions[fid].template_id = id;  // an ordinary function beats it on a tie
            },
            t.generic_lambda ? &lambda : nullptr);
    });
    if (result && method->body && !t.generic_lambda) {
        defer_body(*result, method, PendingBody{id, args, std::nullopt, {}});
    }
    forget_if_failed(t.functions, args, errors_before);
    return result;
}

std::optional<bool> TemplateEngine::type_trait(const std::string& name, const std::vector<TypeRef>& args) const {
    const TypeTable& t = ctx_.types;
    if (name == "__cppi_is_same" && args.size() == 2) {
        return args[0] == args[1];
    }
    if (name == "__cppi_is_const" && args.size() == 1) {
        return t.is_const(args.front());
    }
    std::vector<TypeRef> types;  // the others say the same of a `const int`
    types.reserve(args.size());
    for (const TypeRef arg : args) {
        types.push_back(t.plain(arg));
    }
    if (name == "__cppi_is_base_of" && types.size() == 2) {  // <Base, Derived>
        return t.is_record(types[0]) && t.is_record(types[1]) &&
               (types[0] == types[1] ||
                ctx_.hierarchy.find_base(t.info(types[1]).decl, t.info(types[0]).decl).has_value());
    }
    if (name == "__cppi_is_convertible" && types.size() == 2) {  // <From, To>
        if (t.is_void(types[0]) || t.is_void(types[1])) {
            return t.is_void(types[0]) && t.is_void(types[1]);
        }
        BExpr probe;  // a value of `From`, or the object that it refers to
        probe.type = types[0];
        probe.node = BLoad{};
        if (t.is_reference(types[0])) {
            const TypeInfo& reference = t.info(types[0]);
            probe.type = reference.target;
            probe.is_const = reference.target_const;
            probe.lvalue = reference.count != 1;
        }
        return ctx_.overloads->rank(probe, types[1]) != ConversionRank::None;
    }
    if (types.size() != 1) {
        return std::nullopt;
    }
    const TypeRef type = types[0];
    const TypeKind kind = t.kind(type);
    if (name == "__cppi_is_integral") return t.is_integral(type) && kind != TypeKind::Enum;
    if (name == "__cppi_is_floating_point") return kind == TypeKind::Double;
    if (name == "__cppi_is_arithmetic") return t.is_arithmetic(type) && kind != TypeKind::Enum;
    if (name == "__cppi_is_signed") return t.is_arithmetic(type) && !t.is_unsigned(type) && kind != TypeKind::Bool;
    if (name == "__cppi_is_unsigned") return t.is_unsigned(type) || kind == TypeKind::Bool;
    if (name == "__cppi_is_class") return t.is_record(type);
    if (name == "__cppi_is_pointer") return t.is_pointer(type);
    if (name == "__cppi_is_enum") return t.is_enum(type);
    return std::nullopt;
}

// =============================================================================
// Concepts (C++20)
// =============================================================================

template <class Cache, class Key>
void TemplateEngine::forget_if_failed(Cache& cache, const Key& key, std::size_t errors_before) const {
    if (ctx_.sink.muted() && ctx_.sink.dropped_errors() != errors_before) {
        cache.erase(key);
    }
}

bool TemplateEngine::collect_constraints(TemplateInfo& info, const std::vector<ast::TemplateParam>& params,
                                         const ast::Expr* requires_clause, const ast::Expr* trailing,
                                         SourceRange range) {
    info.value_types.assign(params.size(), nullptr);
    for (std::size_t i = 0; i < params.size(); ++i) {
        const auto& constraint = params[i].constraint;
        if (!constraint) {
            continue;
        }
        const ast::TypeSpec& spec = *constraint;
        if (!find_concept(spec.scope, spec.name)) {
            // `template <int N>` looks like `template <Number T>`: a non-type parameter.
            info.value_types[i] = &spec;
            continue;
        }
        if (!ctx_.features.allow(Feature::Concepts, params[i].range)) {
            return false;
        }
        info.constrained.emplace_back(i, &spec);
    }
    for (const ast::Expr* clause : {requires_clause, trailing}) {
        if (clause != nullptr) {
            if (!ctx_.features.allow(Feature::Concepts, clause->range)) {
                return false;
            }
            info.requirements.push_back(clause);
        }
    }
    (void)range;
    return true;
}

std::optional<std::uint32_t> TemplateEngine::find_concept(const std::vector<std::string>& scope,
                                                          const std::string& name) {
    const Symbol* symbol = scope.empty() ? ctx_.symbols.lookup(name) : ctx_.symbols.lookup_qualified(scope, name);
    if (symbol == nullptr || symbol->kind != SymbolKind::Template || symbol->templates.empty() ||
        !templates_[symbol->templates.front()].is_concept) {
        return std::nullopt;
    }
    return symbol->templates.front();
}

bool TemplateEngine::holds(const ast::Expr& expr) {
    if (ctx_.fn == nullptr) {
        return false;
    }
    const detail::Trial trial(ctx_.sink);
    const std::size_t temps_mark = ctx_.fn->temporaries.size();
    auto bound = ctx_.expressions->bind_condition(expr);
    ctx_.statements->drop_temporaries(temps_mark);
    if (!bound || trial.failed()) {
        return false;  // not even valid for these types: not satisfied
    }
    auto value = ctx_.constants.integer(*bound);
    return value && *value != 0;
}

bool TemplateEngine::evaluate_concept(std::uint32_t id, const std::vector<TypeRef>& args) {
    TemplateInfo& t = templates_[id];
    if (auto it = t.satisfied.find(args); it != t.satisfied.end()) {
        return it->second;
    }
    const ast::Expr* const expr = args.size() == t.params.size() && t.concept_expr != nullptr && concept_depth_ <= 64
                                      ? expanded(t, args, *t.concept_expr)
                                      : nullptr;
    if (expr == nullptr) {
        return false;
    }
    ++concept_depth_;
    std::optional<LibraryScope> library;
    if (t.library) {
        library.emplace(ctx_, t.concept_expr->range);
    }
    const bool result = in_template_scope(t, args, [&] { return holds(*expr); });
    --concept_depth_;
    templates_[id].satisfied[args] = result;
    return result;
}

std::optional<bool> TemplateEngine::concept_holds(const ast::TypeSpec& spec, TypeRef first, SourceRange range) {
    auto id = find_concept(spec.scope, spec.name);
    if (!id) {
        ctx_.report(DiagnosticFactory::unknown_type(range, spec.name, std::nullopt));
        return std::nullopt;
    }
    auto written = written_args(templates_[*id], spec.template_args, {first});
    const auto args = written ? complete_args(templates_[*id], std::move(*written), range) : std::nullopt;
    return args ? std::optional(evaluate_concept(*id, *args)) : std::nullopt;
}

BExprPtr TemplateEngine::named_value(const ast::CallExpr& id, SourceRange range) {
    Symbol* const symbol = ctx_.type_resolver->find(id, id.callee, id.callee_range);
    ctx_.allow_library_name(symbol, id.callee_range, id.callee);
    const bool functions =
        symbol != nullptr && !symbol->templates.empty() && is_function(templates_[symbol->templates.front()]);
    if (functions) {
        return function_value(*symbol, id, range);
    }
    if (symbol == nullptr) {
        ctx_.report(DiagnosticFactory::unknown_identifier(id.callee_range, id.callee, std::nullopt));
        return nullptr;
    }
    const TemplateInfo* const t =
        symbol->kind == SymbolKind::Template ? &templates_[symbol->templates.front()] : nullptr;
    if (t == nullptr || (!t->is_concept && t->variable == nullptr)) {
        if (symbol->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::unsupported_syntax(range, "type name"));
        }
        return nullptr;
    }
    if (t->is_concept && !ctx_.features.allow(Feature::Concepts, range)) {
        return nullptr;
    }
    auto written = written_args(*t, id.template_args);
    if (!written) {
        return nullptr;
    }
    const auto args = complete_args(*t, std::move(*written), range);
    if (!args) {
        ctx_.report(DiagnosticFactory::template_deduction(id.callee_range, id.callee));
        return nullptr;
    }
    const std::uint32_t template_id = symbol->templates.front();
    if (t->is_concept) {
        return ExpressionBinder::constant(TypeTable::kBool, evaluate_concept(template_id, *args) ? 1 : 0, range);
    }
    if (auto why = unsatisfied(*t, *args, range)) {
        ctx_.report(DiagnosticFactory::constraints_not_satisfied(id.callee_range, id.callee, why));
        return nullptr;
    }
    const Symbol* const instance = instantiate_variable(template_id, *args, range);
    return instance != nullptr && instance->kind == SymbolKind::Variable
               ? ctx_.expressions->variable(*instance, display(*t, *args), range)
               : nullptr;
}

BExprPtr TemplateEngine::function_value(const Symbol& symbol, const ast::CallExpr& id, SourceRange range) {
    std::optional<Source> chosen;
    for (const std::uint32_t candidate : symbol.templates) {
        const TemplateInfo& t = templates_[candidate];
        auto written = explicit_args(t, id.template_args, symbol.templates.size() > 1);
        auto args = [&] {
            const detail::Trial trial(ctx_.sink);
            auto all = written ? complete_args(t, std::move(*written), range) : std::nullopt;
            return all && !unsatisfied(t, *all, range) ? std::move(all) : std::nullopt;
        }();
        if (!args) {
            continue;
        }
        if (chosen) {  // which one depends on what it is used for
            ctx_.report(DiagnosticFactory::ambiguous_call(id.callee_range, id.callee, ""));
            return nullptr;
        }
        chosen = Source{candidate, std::move(*args)};
    }
    if (!chosen) {
        ctx_.report(DiagnosticFactory::template_deduction(id.callee_range, id.callee));
        return nullptr;
    }
    const auto function = instantiate_function(chosen->id, chosen->args, range);
    return function ? ctx_.expressions->function_pointer(*function, range) : nullptr;
}

std::optional<std::string> TemplateEngine::unsatisfied(const TemplateInfo& t, const std::vector<TypeRef>& args,
                                                       SourceRange range) {
    if (t.constrained.empty() && t.requirements.empty()) {
        return std::nullopt;
    }
    std::optional<LibraryScope> library;
    if (t.library) {  // it may ask for more than the program's standard has
        library.emplace(ctx_, range);
    }
    const auto constrained = t.constrained;  // copies: evaluating may add templates
    const auto requirements = t.requirements;
    for (const auto& entry : constrained) {
        const std::size_t index = entry.first;
        const ast::TypeSpec* const spec = index < args.size() ? expanded(t, args, *entry.second) : nullptr;
        if (spec == nullptr) {
            continue;
        }
        // Resolved where the template was declared, with its parameters bound: `std::integral... Ts`, each of them.
        const auto each =
            ctx_.types.is_pack(args[index]) ? ctx_.types.pack_elements(args[index]) : std::vector{args[index]};
        for (const TypeRef arg : each) {
            const auto ok = in_template_scope(t, args, [&] { return concept_holds(*spec, arg, range); });
            if (!ok.value_or(false)) {
                return spec->name + "<" + ctx_.types.name(arg) + ">";
            }
        }
    }
    for (const ast::Expr* written : requirements) {
        const ast::Expr* const clause = expanded(t, args, *written);
        if (clause == nullptr || !in_template_scope(t, args, [&] { return holds(*clause); })) {
            return std::string("requires-clause");
        }
    }
    return std::nullopt;
}

BExprPtr TemplateEngine::call(const ast::CallExpr& call, std::vector<BExprPtr> args, SourceRange range) {
    // Compile-time type questions the standard library is built on: `__cppi_is_same<A, B>()`.
    if (call.callee.starts_with("__cppi_is_") && call.scope.empty() && args.empty()) {
        std::vector<TypeRef> types;
        for (const auto& desc : call.template_args) {
            auto resolved = ctx_.type_resolver->resolve(desc);
            if (!resolved || resolved->is_auto) {
                return nullptr;
            }
            types.push_back(resolved->is_const ? ctx_.types.const_of(resolved->type) : resolved->type);
        }
        if (auto answer = type_trait(call.callee, types)) {
            return ExpressionBinder::constant(TypeTable::kBool, *answer ? 1 : 0, range);
        }
    }
    // The prelude's raw storage (std::vector): `__cppi_allocate<T>(n)`, not constructed.
    if (call.callee == "__cppi_allocate" && call.scope.empty() && call.template_args.size() == 1 && args.size() == 1 &&
        ctx_.library_depth > 0) {
        auto resolved = ctx_.type_resolver->resolve(call.template_args.front());
        if (!resolved || resolved->is_auto) {
            return nullptr;
        }
        return ctx_.expressions->allocate(resolved->type, std::move(args.front()), range);
    }
    Symbol* symbol = ctx_.type_resolver->find(call, call.callee, call.callee_range);
    ctx_.allow_library_name(symbol, call.callee_range, call.callee);
    // Member function templates: `Factory::make<int>()`, or `get<int>(x)` inside the class.
    std::optional<std::uint32_t> member_record;
    if (!call.scope.empty() && symbol == nullptr) {
        const Symbol* scope = ctx_.type_resolver->find_scope(call.scope, call.scope_class.get(), call.callee_range);
        if (scope != nullptr && scope->kind == SymbolKind::Type && ctx_.types.is_record(scope->type)) {
            member_record = ctx_.types.info(scope->type).decl;
        }
    } else if (call.scope.empty() && symbol == nullptr && ctx_.fn != nullptr && ctx_.fn->record) {
        member_record = ctx_.fn->record;
    }
    if (member_record && has_member_template(*member_record, call.callee)) {
        auto instances = member_candidates(*member_record, call.callee, call.template_args, args, range);
        const bool with_this = call.scope.empty() && ctx_.fn->has_this;
        if (!with_this) {
            std::erase_if(instances, [&](const Callee& i) { return !ctx_.functions[i.id].is_static; });
            if (instances.empty()) {
                ctx_.report(DiagnosticFactory::template_deduction(call.callee_range, call.callee));
                return nullptr;
            }
            return ctx_.expressions->call_candidates(call.callee, instances, std::move(args), range, call.callee_range,
                                                     nullptr, false);
        }
        auto self = ctx_.expressions->this_object(range);
        if (!self) {
            return nullptr;
        }
        return ctx_.expressions->call_candidates(call.callee, {}, std::move(args), range, call.callee_range,
                                                 std::move(self), true, instances, true);
    }
    if (symbol != nullptr && symbol->kind == SymbolKind::Template && templates_[symbol->templates.front()].alias) {
        const auto type = instantiate_named(symbol, call.template_args, call.callee, call.callee_range);
        return type ? ctx_.expressions->functional_cast(*type, std::move(args), range) : nullptr;
    }
    const bool class_name =
        symbol != nullptr && ((symbol->kind == SymbolKind::Type && origin(symbol->type)) ||
                              (symbol->kind == SymbolKind::Template && templates_[symbol->templates.front()].is_class));
    if (class_name) {
        // `Box<int>(3)`: a temporary of a class template instance, or `Box(3)` (C++17).
        ast::TypeSpec named;
        named.name = call.callee;
        named.scope = call.scope;
        named.scope_class = call.scope_class;
        named.empty_args = call.empty_args;
        named.range = call.callee_range;
        std::optional<TypeRef> type;
        if (!call.template_args.empty() || !lacks_arguments(named)) {
            type = instantiate_named(symbol, call.template_args, call.callee, call.callee_range);
        } else if (ctx_.features.allow(Feature::ClassTemplateDeduction, call.callee_range)) {
            type = deduce_class(named, args, false);
        }
        if (!type) {
            return nullptr;
        }
        return ctx_.expressions->construct_temporary(*type, std::move(args), range, true);
    }
    // `f<int>(x)` names only the templates of `f`, also when ordinary functions share the name.
    const bool has_templates =
        symbol != nullptr &&
        (symbol->kind == SymbolKind::Template || (symbol->kind == SymbolKind::Functions && !symbol->templates.empty()));
    if (!has_templates) {
        if (symbol == nullptr || symbol->kind != SymbolKind::Poisoned) {
            ctx_.report(DiagnosticFactory::unknown_function(call.callee_range, call.callee, std::nullopt));
        }
        return nullptr;
    }
    std::vector<Callee> candidates;
    std::optional<std::string> rejected;                       // a constraint some candidate did not meet
    const std::vector<std::uint32_t> ids = symbol->templates;  // copy: instantiating may add templates
    const std::size_t errors_before = ctx_.sink.errors();
    bool read = false;  // the arguments written are for one of them at least
    for (const std::uint32_t id : ids) {
        const TemplateInfo& t = templates_[id];
        if (!is_function(t)) {
            continue;
        }
        const auto written = explicit_args(t, call.template_args, ids.size() > 1);
        read = read || written;
        const ast::FunctionDecl& decl = function_decl(t);
        auto type_args = written ? deduce_all(t, decl, *written, pointers(args)) : std::nullopt;
        if (!type_args) {
            continue;
        }
        if (auto why = unsatisfied(templates_[id], *type_args, range)) {
            rejected = std::move(why);
            continue;
        }
        if (auto fid = as_candidate(ids.size() > 1, [&] { return instantiate_function(id, *type_args, range); })) {
            candidates.push_back(Callee{false, *fid});
        }
    }
    if (candidates.empty()) {
        if (!read) {
            (void)explicit_args(templates_[ids.front()], call.template_args, false);  // says what is wrong with them
        }
        if (ctx_.sink.errors() == errors_before) {
            ctx_.report(rejected
                            ? DiagnosticFactory::constraints_not_satisfied(call.callee_range, call.callee, rejected)
                            : DiagnosticFactory::template_deduction(call.callee_range, call.callee));
        }
        return nullptr;
    }
    auto chosen = ctx_.overloads->resolve(call.callee, candidates, args, range);
    if (!chosen) {
        return nullptr;
    }
    auto prepared = ctx_.overloads->prepare(*chosen, std::move(args), range);
    if (!prepared) {
        return nullptr;
    }
    return ctx_.expressions->make_call(*chosen, std::move(*prepared), range);
}

BExprPtr TemplateEngine::string_literal(const ast::StringLiteral& literal, SourceRange range) {
    TypeTable& types = ctx_.types;
    const auto cells = static_cast<std::uint32_t>(literal.value.size() + 1);
    const TypeRef type = types.array_of(TypeTable::kChar, cells);
    auto it = literals_.find(literal.value);
    if (it == literals_.end()) {
        BVar storage;
        storage.offset = ctx_.program.global_cells;
        storage.global = true;
        storage.cells = cells;
        ctx_.program.global_cells += cells;
        it = literals_.emplace(literal.value, storage).first;
        // Static storage, filled in before the program starts (no code runs for it).
        ctx_.program.strings.emplace_back(storage.offset, literal.value);
    }
    auto e = ExpressionBinder::make(type, true, range, it->second);
    e->is_const = true;
    return e;
}  // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): owned by the variant

}  // namespace cppi::sema
