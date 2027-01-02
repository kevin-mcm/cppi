/// @file OverloadResolver.cpp
/// @brief Implementation of OverloadResolver.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/OverloadResolver.hpp"

#include "sema/ExpressionBinder.hpp"
#include "sema/InitializerBinder.hpp"
#include "sema/InsideClass.hpp"
#include "sema/Intrinsics.hpp"
#include "sema/TemplateEngine.hpp"
#include "support/DiagnosticFactory.hpp"

#include "ast/Expr.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace cppi::sema {

using detail::DiagnosticFactory;

std::vector<TypeRef> OverloadResolver::param_types(const Callee& callee) const {
    if (callee.intrinsic) {
        return Intrinsics::info(static_cast<Intrinsic>(callee.id), ctx_.types).params;
    }
    std::vector<TypeRef> out;
    if (callee.host) {
        const auto& fn = ctx_.host.function(FunctionId{callee.id});
        for (const TypeId p : fn.params) {
            out.push_back(ctx_.types.from_host(p).value_or(TypeTable::kError));
        }
        return out;
    }
    for (const auto& p : ctx_.functions[callee.id].params) {
        out.push_back(p.type);
    }
    return out;
}

TypeRef OverloadResolver::return_type(const Callee& callee) const {
    if (callee.intrinsic) {
        return Intrinsics::info(static_cast<Intrinsic>(callee.id), ctx_.types).result;
    }
    if (callee.host) {
        return ctx_.types.from_host(ctx_.host.function(FunctionId{callee.id}).result).value_or(TypeTable::kError);
    }
    return ctx_.functions[callee.id].return_type;
}

std::string OverloadResolver::display_name(const Callee& callee) const {
    if (callee.intrinsic) {
        return std::string(Intrinsics::info(static_cast<Intrinsic>(callee.id), ctx_.types).name);
    }
    if (callee.host) {
        return ctx_.host.function(FunctionId{callee.id}).name;
    }
    return ctx_.functions[callee.id].display;
}

std::size_t OverloadResolver::defaults(const Callee& callee) const {
    if (callee.host || callee.intrinsic) {
        return 0;
    }
    std::size_t n = 0;
    const auto& params = ctx_.functions[callee.id].params;
    for (auto it = params.rbegin(); it != params.rend() && it->default_value != nullptr; ++it) {
        ++n;
    }
    return n;
}

std::optional<std::uint32_t> OverloadResolver::conversion_operator(TypeRef record, TypeRef target,
                                                                   bool allow_explicit) const {
    const TypeTable& types = ctx_.types;
    if (!types.is_record(record)) {
        return std::nullopt;
    }
    std::optional<std::uint32_t> found;
    const RecordInfo& info = types.record(record);
    for (const auto& [name, ids] : info.methods) {
        if (!name.starts_with("operator ")) {
            continue;
        }
        for (const std::uint32_t id : ids) {
            const FunctionInfo& fn = ctx_.functions[id];
            if (fn.is_explicit && !allow_explicit) {
                continue;
            }
            const TypeRef result = value_type(fn.return_type);  // `operator T&()` gives a T too
            BExpr probe;
            probe.type = result;
            probe.node = BLoad{};
            if (result == target || (!types.is_record(result) && !types.is_record(target) &&
                                     ctx_.conversions.rank(probe, target) != ConversionRank::None)) {
                if (!found || result == target) {
                    found = id;
                }
            }
        }
    }
    for (const BaseInfo& base : info.bases) {
        if (!found) {
            found = conversion_operator(base.type, target, allow_explicit);  // inherited
        }
    }
    return found;
}

TypeRef OverloadResolver::value_type(TypeRef type) const {
    return ctx_.types.is_reference(type) ? ctx_.types.info(type).target : type;
}

std::optional<std::uint32_t> OverloadResolver::reference_operator(TypeRef record, TypeRef param) const {
    const TypeTable& types = ctx_.types;
    if (!types.is_record(record) || types.is_rvalue_reference(param)) {
        return std::nullopt;
    }
    const auto found = conversion_operator(record, types.info(param).target, false);
    if (!found) {
        return std::nullopt;
    }
    const TypeRef result = ctx_.functions[*found].return_type;
    const bool refers = types.is_reference(result) && types.info(result).target == types.info(param).target &&
                        (types.info(param).target_const || !types.info(result).target_const);
    return refers ? found : std::nullopt;
}

bool OverloadResolver::closer(const BExpr& arg, TypeRef a, TypeRef b) const {
    const TypeTable& types = ctx_.types;
    if (types.is_reference(a) && types.is_reference(b) && types.info(a).target == types.info(b).target) {
        if (types.is_rvalue_reference(a) != types.is_rvalue_reference(b)) {
            return types.is_rvalue_reference(a) && (arg.braced != nullptr || arg.expiring || !arg.lvalue);
        }
        return !types.info(a).target_const && types.info(b).target_const;
    }
    if (arg.braced != nullptr) {
        return false;
    }
    if (types.is_pointer(a) && types.is_pointer(b) && types.info(a).target == types.info(b).target) {
        return !types.info(a).target_const && types.info(b).target_const;  // an `int*` for `int*`, and not `const int*`
    }
    const TypeRef to_a = value_type(a);
    const TypeRef to_b = value_type(b);
    if (!types.is_record(arg.type) || types.is_record(to_a) || types.is_record(to_b)) {
        return false;
    }
    const auto operation = conversion_operator(arg.type, to_a, false);
    if (!operation || operation != conversion_operator(arg.type, to_b, false)) {
        return false;
    }
    BExpr probe;
    probe.type = value_type(ctx_.functions[*operation].return_type);
    probe.node = BLoad{};
    return ctx_.conversions.rank(probe, to_a) < ctx_.conversions.rank(probe, to_b);
}

bool OverloadResolver::converts_by_operator(TypeRef record, TypeRef target, bool allow_explicit) const {
    return conversion_operator(record, target, allow_explicit).has_value();
}

bool OverloadResolver::converts_by_constructor(const BExpr& arg, TypeRef record) const {
    const TypeTable& types = ctx_.types;
    if (!types.is_record(record) || arg.type == record || types.is_void(arg.type)) {
        return false;
    }
    const auto converts = [&](std::uint32_t id) {
        const FunctionInfo& fn = ctx_.functions[id];
        if (fn.params.empty() || fn.is_explicit || fn.access != ast::Access::Public) {
            return false;
        }
        const std::size_t optional = defaults(Callee{false, id});
        if (fn.params.size() - optional > 1) {
            return false;
        }
        const TypeRef p = fn.params.front().type;
        // Only standard conversions on the way into the constructor.
        const TypeRef target = types.is_reference(p) ? types.info(p).target : p;
        if (types.is_record(target) && target != arg.type) {
            return false;
        }
        return rank(arg, p) < ConversionRank::UserDefined;
    };
    if (std::ranges::any_of(types.record(record).constructors, converts)) {
        return true;
    }
    // A constructor template: its instance for this argument. Not muted: a body bound during a
    // trial would leave the class templates it uses without their members (define_if_pending).
    const std::vector<const BExpr*> args{&arg};
    const auto instances = ctx_.templates->constructor_candidates(types.info(record).decl, args, arg.range);
    return std::ranges::any_of(instances, [&](const Callee& c) { return converts(c.id); });
}

bool OverloadResolver::converts_to_record(const BExpr& arg, TypeRef record) const {
    return converts_by_constructor(arg, record) || converts_by_operator(arg.type, record, false);
}

ConversionRank OverloadResolver::braced_rank(const ast::InitList& list, TypeRef param) const {
    const TypeTable& types = ctx_.types;
    TypeRef target = param;
    if (types.is_reference(param)) {
        const TypeInfo& ref = types.info(param);
        // A braced list makes a temporary: it binds const T& and T&&, not T&.
        if (!ref.target_const && !types.is_rvalue_reference(param)) {
            return ConversionRank::None;
        }
        target = ref.target;
    }
    if (const auto element = ctx_.initializers->initializer_list_element(target)) {
        // `v = {4, 5}` prefers operator=(initializer_list<T>)
        return ctx_.initializers->elements_convert(list, *element) ? ConversionRank::Exact : ConversionRank::None;
    }
    if (types.is_record(target)) {
        return ConversionRank::UserDefined;  // a constructor, or the aggregate's members
    }
    if (types.is_scalar(target) && list.elements.size() <= 1) {
        return ConversionRank::Conversion;
    }
    return ConversionRank::None;
}

ConversionRank OverloadResolver::rank(const BExpr& arg, TypeRef param) const {
    const TypeTable& types = ctx_.types;
    if (arg.braced != nullptr) {
        return braced_rank(*arg.braced, param);
    }
    if (types.is_error(arg.type) || types.is_error(param)) {
        return ConversionRank::Exact;
    }
    if (types.is_reference(param)) {
        const TypeInfo& ref = types.info(param);
        const bool same = arg.type == ref.target;
        const bool derived = types.is_record(arg.type) && types.is_record(ref.target) &&
                             ctx_.hierarchy.find_base(types.info(arg.type).decl, types.info(ref.target).decl);
        const bool rvalue_arg = arg.expiring || !arg.lvalue;
        if (types.is_rvalue_reference(param)) {
            // T&& binds expiring objects and plain values, never named lvalues.
            if (!rvalue_arg) {
                return ConversionRank::None;
            }
            if (arg.lvalue && (same || derived) && !arg.is_const) {
                return same ? ConversionRank::Exact : ConversionRank::Conversion;
            }
            if (types.is_record(ref.target)) {
                return converts_to_record(arg, ref.target) ? ConversionRank::UserDefined : ConversionRank::None;
            }
            return rank(arg, ref.target);
        }
        if (arg.lvalue && (same || derived) && (ref.target_const || !arg.is_const)) {
            if (arg.expiring) {
                // An expiring object may bind const T&, but T&& is a better match.
                return ref.target_const ? ConversionRank::Promotion : ConversionRank::None;
            }
            return same ? ConversionRank::Exact : ConversionRank::Conversion;
        }
        if (!ref.target_const) {
            // A non-const reference needs a modifiable lvalue, or an operator that gives one.
            return reference_operator(arg.type, param) ? ConversionRank::UserDefined : ConversionRank::None;
        }
        if (types.is_record(ref.target)) {
            if (derived) {
                return ConversionRank::Conversion;
            }
            if (arg.type == ref.target) {
                return ConversionRank::Promotion;  // a temporary of the same class (T&& would be exact)
            }
            return converts_to_record(arg, ref.target) ? ConversionRank::UserDefined : ConversionRank::None;
        }
        return rank(arg, ref.target);
    }
    if (types.is_record(param)) {
        if (arg.type == param) {
            return ConversionRank::Exact;
        }
        if (types.is_record(arg.type)) {
            if (const auto path = ctx_.hierarchy.find_base(types.info(arg.type).decl, types.info(param).decl)) {
                return path->ambiguous ? ConversionRank::None : ConversionRank::Conversion;
            }
        }
        return converts_to_record(arg, param) ? ConversionRank::UserDefined : ConversionRank::None;
    }
    if (types.is_array(arg.type) && arg.lvalue) {
        // Array-to-pointer decay is an exact match.
        BExpr decayed;
        decayed.type = ctx_.types.pointer_to(types.info(arg.type).target, arg.is_const);
        decayed.node = BConst{1};
        return ctx_.conversions.rank(decayed, param);
    }
    if (types.is_record(arg.type)) {
        return converts_by_operator(arg.type, param, false) ? ConversionRank::UserDefined : ConversionRank::None;
    }
    if (types.is_void(arg.type)) {
        return ConversionRank::None;
    }
    return ctx_.conversions.rank(arg, param);
}

std::string OverloadResolver::describe(const std::vector<BExprPtr>& args) const {
    std::string out;
    for (const auto& a : args) {
        if (!out.empty()) {
            out += ", ";
        }
        out += ctx_.types.name(a->type);
    }
    return out;
}

void OverloadResolver::report_single(const std::string& name, const Callee& callee, const std::vector<BExprPtr>& args,
                                     SourceRange call_range) {
    const auto params = param_types(callee);
    const std::size_t optional = defaults(callee);
    if (args.size() > params.size() || args.size() + optional < params.size()) {
        ctx_.report(DiagnosticFactory::argument_count_mismatch(call_range, name, params.size(), args.size()));
        return;
    }
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (rank(*args[i], params[i]) != ConversionRank::None) {
            continue;
        }
        const TypeRef p = params[i];
        if (ctx_.types.is_reference(p) && !ctx_.types.info(p).target_const &&
            (args[i]->type == ctx_.types.info(p).target)) {
            ctx_.report(DiagnosticFactory::reference_needs_lvalue(args[i]->range, ctx_.types.name(p)));
            return;
        }
        const TypeRef expected = ctx_.types.is_reference(p) ? ctx_.types.info(p).target : p;
        ctx_.report(DiagnosticFactory::argument_type_mismatch(args[i]->range, name, i + 1, ctx_.types.name(expected),
                                                              ctx_.types.name(args[i]->type)));
        return;
    }
}

std::optional<Callee> OverloadResolver::resolve(const std::string& name, const std::vector<Callee>& candidates,
                                                const std::vector<BExprPtr>& args, SourceRange call_range) {
    auto chosen = choose(name, candidates, args, call_range);
    if (chosen && !chosen->host && !chosen->intrinsic && ctx_.functions[chosen->id].deleted) {
        const FunctionInfo& fn = ctx_.functions[chosen->id];
        ctx_.report(DiagnosticFactory::deleted_function(call_range, fn.display, fn.deleted_member));
        return std::nullopt;
    }
    return chosen;
}

std::optional<Callee> OverloadResolver::choose(const std::string& name, const std::vector<Callee>& candidates,
                                               const std::vector<BExprPtr>& args, SourceRange call_range) {
    if (candidates.size() == 1) {
        const auto params = param_types(candidates.front());
        const std::size_t optional = defaults(candidates.front());
        bool ok = args.size() <= params.size() && args.size() + optional >= params.size();
        for (std::size_t i = 0; ok && i < args.size(); ++i) {
            ok = rank(*args[i], params[i]) != ConversionRank::None;
        }
        if (!ok) {
            report_single(name, candidates.front(), args, call_range);
            return std::nullopt;
        }
        return candidates.front();
    }

    struct Viable {
        Callee callee;
        std::vector<ConversionRank> ranks;
        std::vector<TypeRef> params;
    };
    std::vector<Viable> viable;
    for (const Callee& c : candidates) {
        const auto params = param_types(c);
        const std::size_t optional = defaults(c);
        if (args.size() > params.size() || args.size() + optional < params.size()) {
            continue;
        }
        Viable v{c, {}, params};
        bool ok = true;
        for (std::size_t i = 0; i < args.size() && ok; ++i) {
            const ConversionRank r = rank(*args[i], params[i]);
            ok = r != ConversionRank::None;
            v.ranks.push_back(r);
        }
        if (ok) {
            viable.push_back(std::move(v));
        }
    }
    if (viable.empty()) {
        ctx_.report(DiagnosticFactory::no_matching_function(call_range, name, describe(args)));
        return std::nullopt;
    }
    const auto from_template = [&](const Callee& c) {
        return !c.host && !c.intrinsic && ctx_.functions[c.id].template_id.has_value();
    };
    auto better = [&](const Viable& a, const Viable& b) {
        bool strictly = false;
        for (std::size_t i = 0; i < a.ranks.size(); ++i) {
            const bool tie = a.ranks[i] == b.ranks[i] && a.params[i] != b.params[i];
            if (a.ranks[i] > b.ranks[i] || (tie && closer(*args[i], b.params[i], a.params[i]))) {
                return false;
            }
            strictly = strictly || a.ranks[i] < b.ranks[i] || (tie && closer(*args[i], a.params[i], b.params[i]));
        }
        if (strictly || !from_template(b.callee)) {
            return strictly;
        }
        // On equal conversions an ordinary function beats a template instance, and the instance of a
        // template that is for less, the one of another ([over.match.best]).
        return !from_template(a.callee) || ctx_.templates->more_specialized(a.callee.id, b.callee.id);
    };
    for (const Viable& v : viable) {
        const bool best = std::all_of(viable.begin(), viable.end(),
                                      [&](const Viable& other) { return &other == &v || better(v, other); });
        if (best) {
            return v.callee;
        }
    }
    ctx_.report(DiagnosticFactory::ambiguous_call(call_range, name, describe(args)));
    return std::nullopt;
}

std::optional<std::vector<BExprPtr>> OverloadResolver::prepare(const Callee& callee, std::vector<BExprPtr> args,
                                                               SourceRange call_range) {
    const auto params = param_types(callee);
    // Default arguments are bound at the call site, with the names of where they are written.
    if (!callee.host && !callee.intrinsic) {
        const auto& info = ctx_.functions[callee.id];
        for (std::size_t i = args.size(); i < params.size(); ++i) {
            if (info.params[i].default_value == nullptr) {
                return std::nullopt;
            }
            auto visible = ctx_.symbols.isolate(*info.params[i].default_home);
            auto value = [&] {
                std::optional<ClassAccess> access;  // `void wait(int time = kUsual);`, with a private kUsual
                if (info.record) {
                    access.emplace(ctx_, *info.record);
                }
                return ctx_.expressions->bind(*info.params[i].default_value);
            }();
            ctx_.symbols.restore(std::move(visible));
            if (!value) {
                return std::nullopt;
            }
            value->range = call_range;
            args.push_back(std::move(value));
        }
    }
    std::vector<BExprPtr> out;
    out.reserve(args.size());
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i]->braced != nullptr) {
            // `f({5, 2})`: a temporary of the parameter's type, list-initialized.
            const TypeRef param = ctx_.types.is_reference(params[i]) ? ctx_.types.info(params[i]).target : params[i];
            args[i] = ctx_.expressions->list_temporary(param, *args[i]->braced, args[i]->range);
            if (!args[i]) {
                return std::nullopt;
            }
        }
        auto prepared = ctx_.expressions->as_argument(std::move(args[i]), params[i]);
        if (!prepared) {
            return std::nullopt;
        }
        out.push_back(std::move(prepared));
    }
    return out;
}

}  // namespace cppi::sema
