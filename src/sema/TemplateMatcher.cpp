/// @file TemplateMatcher.cpp
/// @brief Implementation of TemplateMatcher.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/TemplateMatcher.hpp"

#include "sema/ExpressionBinder.hpp"
#include "sema/TemplateEngine.hpp"
#include "sema/TypeResolver.hpp"
#include "support/Trial.hpp"

#include <algorithm>
#include <utility>

namespace cppi::sema {

namespace {

/// True if the function `name` of the library gives a value to what it takes by reference: with a constant, the
/// call is what is wrong, and not something inside the library.
bool gives_values(std::string_view name) {
    return name == "swap" || name == "exchange" || name == "advance" || name == "iter_swap";
}

/// `auto x` of a generic lambda deduces auto#k, as `T x` deduces T.
ast::TypeSpec numbered(const ast::TypeSpec& spec, std::size_t& next_auto) {
    ast::TypeSpec named;
    named.name = "auto#" + std::to_string(next_auto++);
    named.range = spec.range;
    named.is_const = spec.is_const;
    return named;
}

bool is_reference(const ast::Declarator& declarator) {
    return !declarator.parts.empty() && (declarator.parts.back().kind == ast::DeclaratorKind::Reference ||
                                         declarator.parts.back().kind == ast::DeclaratorKind::RvalueReference);
}

}  // namespace

bool TemplateMatcher::is_parameter(const ast::TypeSpec& spec) const {
    return spec.scope.empty() && spec.template_args.empty() && !spec.empty_args && !spec.decltype_of &&
           std::ranges::find(t_.params, spec.name) != t_.params.end();
}

bool TemplateMatcher::is_pack(const std::string& name) const {
    const auto param = std::ranges::find(t_.params, name);
    return param != t_.params.end() && t_.packs[static_cast<std::size_t>(param - t_.params.begin())];
}

bool TemplateMatcher::bind(const std::string& name, TypeRef type) {
    const auto [known, added] = bindings_.emplace(name, type);
    if (added || known->second == type) {
        return true;
    }
    // The same number with another type: the parameter has its own.
    const TypeTable& types = ctx_.types;
    return types.kind(type) == TypeKind::TemplateValue && types.kind(known->second) == TypeKind::TemplateValue &&
           types.template_value_of(type) == types.template_value_of(known->second);
}

bool TemplateMatcher::give(const std::vector<TypeRef>& written) {
    std::size_t next = 0;
    for (std::size_t i = 0; i < t_.params.size() && next < written.size(); ++i) {
        given_.insert(t_.params[i]);
        if (t_.packs[i]) {
            bindings_[t_.params[i]] =
                ctx_.types.pack_of(std::vector(written.begin() + static_cast<std::ptrdiff_t>(next), written.end()));
            next = written.size();
        } else {
            bindings_[t_.params[i]] = written[next++];
        }
    }
    return next == written.size();
}

template <class F>
bool TemplateMatcher::elements(const std::vector<std::string>& names, std::size_t count, F match_one) {
    // For each element, the packs of the pattern are parameters like any other.
    struct Pack {
        std::string name;
        bool given = false;  // its first elements are written, and there can be more
        bool known = false;  // found before: it has to be the same
        std::vector<TypeRef> before;
        std::vector<TypeRef> found;
    };
    std::vector<Pack> packs;
    for (const std::string& name : names) {
        if (!is_pack(name)) {
            continue;
        }
        Pack pack{name, given_.contains(name), false, {}, {}};
        if (const auto bound = bindings_.find(name); bound != bindings_.end()) {
            pack.before = ctx_.types.pack_elements(bound->second);
            pack.known = !pack.given;
            bindings_.erase(bound);
        }
        given_.erase(name);
        packs.push_back(std::move(pack));
    }
    bool ok = true;
    for (std::size_t i = 0; ok && i < count; ++i) {
        for (const Pack& pack : packs) {
            if (pack.given && i < pack.before.size()) {
                bindings_[pack.name] = pack.before[i];
                given_.insert(pack.name);
            }
        }
        ok = match_one(i);
        for (Pack& pack : packs) {
            if (const auto bound = bindings_.find(pack.name); bound != bindings_.end()) {
                pack.found.push_back(bound->second);
                bindings_.erase(bound);
            }
            given_.erase(pack.name);
        }
    }
    for (Pack& pack : packs) {
        if (pack.given) {
            for (std::size_t i = pack.found.size(); i < pack.before.size(); ++i) {
                pack.found.push_back(pack.before[i]);
            }
            given_.insert(pack.name);
        } else if (pack.known) {
            ok = ok && pack.found == pack.before;
        } else if (pack.found.size() != count) {
            continue;  // the pattern does not say them
        }
        bindings_[pack.name] = ctx_.types.pack_of(pack.found);
    }
    return ok;
}

// =============================================================================
// Calls
// =============================================================================

bool TemplateMatcher::call(const std::vector<ast::Param>& params, const std::vector<const BExpr*>& args) {
    std::size_t next = 0;
    std::size_t next_auto = 0;
    for (std::size_t i = 0; i < params.size(); ++i) {
        const ast::Param& param = params[i];
        const bool is_auto = t_.generic_lambda && param.type.name == "auto";
        const ast::TypeSpec spec = is_auto ? numbered(param.type, next_auto) : ast::TypeSpec{};
        const ast::TypeSpec& type = is_auto ? spec : param.type;
        if (!param.is_pack) {
            if (next < args.size()) {
                if (!argument(type, param.declarator, *args[next])) {
                    return false;
                }
                ++next;
            }
            continue;
        }
        const std::vector<std::string> names = is_auto ? std::vector{spec.name} : param.expands;
        std::size_t count = args.size() - next;
        if (i + 1 < params.size()) {  // `Ts... xs, int last`: only what is written
            count = 0;
            for (const std::string& name : names) {
                if (const auto bound = bindings_.find(name); is_pack(name) && bound != bindings_.end()) {
                    count = std::min(ctx_.types.pack_elements(bound->second).size(), args.size() - next);
                }
            }
        }
        if (!elements(names, count, [&](std::size_t k) { return argument(type, param.declarator, *args[next + k]); })) {
            return false;
        }
        next += count;
    }
    return next == args.size();
}

bool TemplateMatcher::argument(const ast::TypeSpec& spec, const ast::Declarator& declarator, const BExpr& arg) {
    if (is_parameter(spec) && given_.contains(spec.name)) {
        return true;
    }
    if (arg.braced != nullptr) {
        return braced(spec, *arg.braced);
    }
    TypeTable& types = ctx_.types;
    Parts parts = declarator.parts;
    Qualified actual{arg.type, arg.is_const};
    if (!is_reference(declarator)) {  // a copy of it, which can change
        if (types.is_array(actual.type)) {
            actual.type = types.pointer_to(types.info(actual.type).target, arg.is_const);
        } else if (types.is_function(actual.type)) {
            actual.type = types.pointer_to(actual.type);
        }
        actual.is_const = false;
        if (!parts.empty() && parts.back().kind == ast::DeclaratorKind::Array) {  // `T a[]` is `T* a`
            if (!types.is_pointer(actual.type)) {
                return false;
            }
            const TypeInfo pointer = types.info(actual.type);
            return match(spec, parts.first(parts.size() - 1), {pointer.target, pointer.target_const}, Mode::Call);
        }
        return match(spec, parts, actual, Mode::Call);
    }
    const bool rvalue = parts.back().kind == ast::DeclaratorKind::RvalueReference;
    parts = parts.first(parts.size() - 1);
    if (rvalue && arg.lvalue && !arg.expiring) {
        // T&&, with the template's own T, also takes an lvalue: T is then a reference
        // to it, and T& && is T& ([temp.deduct.call]).
        if (t_.is_class || !parts.empty() || spec.is_const || !is_parameter(spec)) {
            return false;
        }
        actual = {types.reference_to(arg.type, arg.is_const), false};
    }
    return match(spec, parts, actual, Mode::Call);
}

bool TemplateMatcher::braced(const ast::TypeSpec& spec, const ast::InitList& list) {
    const Symbol* const symbol = spec.template_args.size() == 1 ? find(spec) : nullptr;
    if (symbol == nullptr || symbol->kind != SymbolKind::Template ||
        !ctx_.templates->is_library_template(symbol->templates.front(), "initializer_list")) {
        return true;  // it says nothing
    }
    return std::ranges::all_of(list.elements, [&](const ast::Expr& element) {
        const auto bound = ctx_.expressions->bind_unevaluated(element);
        return bound != nullptr &&
               argument(spec.template_args.front().spec, spec.template_args.front().declarator, *bound);
    });
}

// =============================================================================
// Types
// =============================================================================

bool TemplateMatcher::signature(const ast::FunctionDecl& decl, const std::vector<TypeRef>& types, TypeRef result) {
    const auto same = [&](const ast::Param& param, TypeRef type) {
        ast::TypeSpec spec = param.type;
        spec.is_const = spec.is_const && !param.declarator.parts.empty();  // `const int n` takes an int
        return match(spec, param.declarator.parts, {type, false}, Mode::Exact);
    };
    std::size_t next = 0;
    for (const ast::Param& param : decl.params) {
        if (param.is_pack) {
            const std::size_t count = types.size() - next;
            if (!elements(param.expands, count, [&](std::size_t k) { return same(param, types[next + k]); })) {
                return false;
            }
            next = types.size();
        } else if (next == types.size() || !same(param, types[next])) {
            return false;
        } else {
            ++next;
        }
    }
    const bool says_result = !decl.trailing_return && decl.return_type.name != "auto";
    return next == types.size() &&
           (!says_result || match(decl.return_type, decl.declarator.parts, {result, false}, Mode::Exact));
}

bool TemplateMatcher::parameters(const std::vector<ast::Param>& params, const std::vector<TypeRef>& types,
                                 std::size_t pack) {
    const TypeTable& table = ctx_.types;
    const auto fits = [&](const ast::Param& param, TypeRef type) {
        const bool refers = is_reference(param.declarator);
        Parts parts = param.declarator.parts;
        ast::TypeSpec spec = param.type;
        Qualified actual{type, false};
        if (table.is_reference(type)) {
            actual = {table.info(type).target, table.info(type).target_const && refers};
        }
        if (refers) {
            parts = parts.first(parts.size() - 1);
        }
        // That the whole is const does not count: between two references, it decides at the end.
        actual.is_const = false;
        std::vector<ast::DeclaratorPart> whole(parts.begin(), parts.end());
        if (std::ranges::all_of(whole, [](const auto& part) { return part.kind == ast::DeclaratorKind::Array; })) {
            spec.is_const = false;
        } else {
            whole.back().is_const = false;
        }
        return match(spec, whole, actual, Mode::Exact);
    };
    std::size_t next = 0;
    for (const ast::Param& param : params) {
        if (param.is_pack) {
            const std::size_t count = types.size() - next;
            if (!elements(param.expands, count, [&](std::size_t k) { return fits(param, types[next + k]); })) {
                return false;
            }
            next = types.size();
        } else if (next == types.size() || next >= pack || !fits(param, types[next])) {
            return false;
        } else {
            ++next;
        }
    }
    return next == types.size() || next == pack;
}

bool TemplateMatcher::match(const ast::TypeSpec& spec, Parts parts, Qualified actual, Mode mode) {
    TypeTable& types = ctx_.types;
    while (!parts.empty()) {
        const ast::DeclaratorPart& part = parts.back();
        parts = parts.first(parts.size() - 1);
        const TypeInfo info = types.info(actual.type);
        switch (part.kind) {
            case ast::DeclaratorKind::Pointer:
                if (!types.is_pointer(actual.type) || (mode == Mode::Exact && part.is_const != actual.is_const)) {
                    return false;
                }
                actual = {info.target, info.target_const};
                break;
            case ast::DeclaratorKind::Reference:
            case ast::DeclaratorKind::RvalueReference:
                if (!types.is_reference(actual.type) ||
                    types.is_rvalue_reference(actual.type) != (part.kind == ast::DeclaratorKind::RvalueReference)) {
                    return false;
                }
                actual = {info.target, info.target_const};
                break;
            case ast::DeclaratorKind::Array: {
                if (!types.is_array(actual.type) || (part.size == nullptr) != (info.count == 0)) {
                    return false;
                }
                // `T (&a)[N]` says N. Whoever asks compares a number.
                const auto* const size = part.size ? std::get_if<ast::Identifier>(&part.size->node) : nullptr;
                if (size != nullptr && size->scope.empty() &&
                    std::ranges::find(t_.params, size->name) != t_.params.end() &&
                    !bind(size->name, types.template_value(TypeTable::kInt, info.count))) {
                    return false;
                }
                actual.type = info.target;
                break;
            }
            case ast::DeclaratorKind::Function: {
                if (!types.is_function(actual.type)) {
                    return false;
                }
                const auto signature = types.signature(actual.type);  // copy: matching adds types
                if (!list(part.params, signature.second, 0)) {
                    return false;
                }
                actual = {signature.first, false};
                break;
            }
        }
    }
    return match(spec, actual, mode);
}

bool TemplateMatcher::match(const ast::TypeSpec& spec, Qualified actual, Mode mode) {
    const bool of_parameter =
        !spec.scope.empty() && std::ranges::find(t_.params, spec.scope.front()) != t_.params.end();
    if (spec.decltype_of || spec.scope_class || of_parameter) {
        return true;  // it says the type itself, from the parameters
    }
    if (spec.is_const) {
        if (mode == Mode::Exact && !actual.is_const) {
            return false;
        }
        actual.is_const = false;
    }
    if (is_parameter(spec)) {
        // `T& x` with something const: T is const.
        const bool keeps = actual.is_const && (mode == Mode::Exact || !t_.library || !gives_values(t_.name));
        return bind(spec.name, keeps ? ctx_.types.const_of(actual.type) : actual.type);
    }
    if (mode == Mode::Exact && actual.is_const) {
        return false;
    }
    if (!spec.template_args.empty() || spec.empty_args) {
        return match_class(spec, actual.type, mode);
    }
    return mode == Mode::Call || is_type(spec, actual.type);
}

bool TemplateMatcher::match_class(const ast::TypeSpec& spec, TypeRef actual, Mode mode) {
    const Symbol* const symbol = find(spec);
    if (symbol == nullptr) {
        return false;
    }
    const TemplateEngine& engine = *ctx_.templates;
    std::optional<std::uint32_t> id;
    if (symbol->kind == SymbolKind::Template) {
        id = symbol->templates.front();
        if (engine.info(*id).alias != nullptr) {
            return match_alias(engine.info(*id), spec, {actual, false}, mode);
        }
    } else if (symbol->kind == SymbolKind::Type) {
        // Inside a class template its name is the class being made, and `Span<R>` names the template again.
        const auto itself = engine.origin(symbol->type);
        id = itself ? std::optional(itself->first) : std::nullopt;
    }
    if (!id) {
        return false;
    }
    if (const auto from = engine.origin(actual); from && from->first == *id) {
        const TemplateInfo& made = engine.info(*id);
        const auto optional = std::ranges::count_if(made.defaults, [](const auto* value) { return value != nullptr; });
        return list(spec.template_args, flat(from->second), static_cast<std::size_t>(optional));
    }
    if (mode == Mode::Exact || !ctx_.types.is_record(actual)) {
        return false;
    }
    const auto bases = ctx_.types.record(actual).bases;  // copy: matching adds types
    return std::ranges::any_of(bases, [&](const BaseInfo& base) {
        const Bindings before = bindings_;
        if (match_class(spec, base.type, mode)) {
            return true;
        }
        bindings_ = before;
        return false;
    });
}

bool TemplateMatcher::match_alias(const TemplateInfo& alias, const ast::TypeSpec& spec, Qualified actual, Mode mode) {
    TemplateMatcher own(ctx_, alias);  // what the alias's own parameters are
    if (!own.match(alias.alias->spec, alias.alias->declarator.parts, actual, mode)) {
        return false;
    }
    std::vector<TypeRef> args;
    for (const std::string& param : alias.params) {
        const auto bound = own.bindings_.find(param);
        if (bound == own.bindings_.end()) {
            return true;  // it does not say them all
        }
        args.push_back(bound->second);
    }
    return list(spec.template_args, flat(args), args.size());
}

bool TemplateMatcher::list(const std::vector<ast::TypeDesc>& patterns, const std::vector<TypeRef>& actual,
                           std::size_t optional) {
    std::size_t next = 0;
    for (std::size_t i = 0; i < patterns.size(); ++i) {
        const ast::TypeDesc& pattern = patterns[i];
        if (!pattern.expands.empty()) {
            if (i + 1 != patterns.size()) {
                return true;  // where it ends is not known
            }
            return elements(pattern.expands, actual.size() - next,
                            [&](std::size_t k) { return one(pattern, actual[next + k]); });
        }
        if (next == actual.size() || !one(pattern, actual[next])) {
            return false;
        }
        ++next;
    }
    return next + optional >= actual.size();
}

bool TemplateMatcher::instance(const std::vector<ast::TypeDesc>& pattern, const std::vector<TypeRef>& args) {
    return list(pattern, flat(args), args.size());
}

bool TemplateMatcher::one(const ast::TypeDesc& pattern, TypeRef actual) {
    const TypeTable& types = ctx_.types;
    if (types.kind(actual) == TypeKind::TemplateValue) {
        // `Buffer<T, N>` says N. Whoever asks compares a number.
        const bool parameter = pattern.declarator.parts.empty() && is_parameter(pattern.spec);
        return !parameter || bind(pattern.spec.name, actual);
    }
    return !pattern.value &&
           match(pattern.spec, pattern.declarator.parts, {types.plain(actual), types.is_const(actual)}, Mode::Exact);
}

bool TemplateMatcher::is_type(const ast::TypeSpec& spec, TypeRef actual) {
    const detail::Trial trial(ctx_.sink);
    auto visible = ctx_.symbols.isolate(t_.home);
    const auto named = ctx_.type_resolver->resolve_spec(spec);
    ctx_.symbols.restore(std::move(visible));
    return named && named->type == actual;
}

const Symbol* TemplateMatcher::find(const ast::TypeSpec& spec) const {
    // The name means what it meant where the template was declared (`variant` inside namespace std).
    const auto lookup = [&]() -> const Symbol* {
        return spec.scope.empty() ? ctx_.symbols.lookup(spec.name)
                                  : ctx_.symbols.lookup_qualified(spec.scope, spec.name);
    };
    const Symbol* symbol = nullptr;
    if (!t_.home.empty()) {
        auto visible = ctx_.symbols.isolate(t_.home);
        symbol = lookup();
        ctx_.symbols.restore(std::move(visible));
    }
    return symbol != nullptr ? symbol : lookup();
}

std::vector<TypeRef> TemplateMatcher::flat(const std::vector<TypeRef>& args) const {
    std::vector<TypeRef> out;
    for (const TypeRef arg : args) {
        if (ctx_.types.is_pack(arg)) {
            const std::vector<TypeRef>& inside = ctx_.types.pack_elements(arg);
            out.insert(out.end(), inside.begin(), inside.end());
        } else {
            out.push_back(arg);
        }
    }
    return out;
}

}  // namespace cppi::sema
