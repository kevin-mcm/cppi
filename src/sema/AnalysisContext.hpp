#pragma once

/// @file AnalysisContext.hpp
/// @brief Everything the analyzer's collaborators share while binding one
/// program (Mediator: binders reach each other through here, not directly).
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/AnalysisResult.hpp"
#include "sema/ClassHierarchy.hpp"
#include "sema/ConstEvaluator.hpp"
#include "sema/ConstexprInterpreter.hpp"
#include "sema/FeatureGate.hpp"
#include "sema/FunctionContext.hpp"
#include "sema/FunctionInfo.hpp"
#include "sema/ImplicitConversions.hpp"
#include "sema/SymbolTable.hpp"
#include "sema/TypeTable.hpp"
#include "support/DiagnosticFactory.hpp"
#include "support/DiagnosticSink.hpp"

#include <cppi/HostRegistry.hpp>
#include <cppi/Options.hpp>

#include <deque>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace cppi::sema {

/// Forward declarations of the collaborators that share the context.
class DeclarationBinder;
class ExpressionBinder;
class InitializerBinder;
class OverloadResolver;
class PendingBodies;
class StatementBinder;
class TemplateEngine;
class TypeResolver;

/// Shared state of one analysis: the host, the options, the diagnostics, the
/// type table and every table the binders fill. The binders reach each other
/// through the pointers at the end.
class AnalysisContext {
public:
    /// @param host_registry What the host exposes to player code.
    /// @param level_options Standard and locked features.
    /// @param diagnostics   Where diagnostics are appended.
    AnalysisContext(const HostRegistry& host_registry, const Options& level_options,
                    std::vector<Diagnostic>& diagnostics)
        : host(host_registry),
          options(level_options),
          sink(diagnostics),
          types_ptr(std::make_shared<TypeTable>()),
          types(*types_ptr),
          hierarchy(types),
          conversions(types, hierarchy),
          constants(types),
          features(options, sink),
          interpreter(constants, types, functions, program) {
        constants.attach(&interpreter);
    }
    AnalysisContext(const AnalysisContext&) = delete;
    AnalysisContext& operator=(const AnalysisContext&) = delete;
    AnalysisContext(AnalysisContext&&) = delete;
    AnalysisContext& operator=(AnalysisContext&&) = delete;
    ~AnalysisContext() = default;

    /// Reports a diagnostic, moving it to the player's code when it comes from
    /// the standard library or an implicit member function.
    void report(Diagnostic d) {
        // Problems inside the standard library prelude are reported where the
        // player's code used it.
        const bool in_library = library_depth > 0 && library_site.begin.line != 0;
        if (in_library) {
            d.range = library_site;
        } else if (d.range.begin.line == 0 && implicit_site.begin.line != 0) {
            d.range = implicit_site;
        }
        // Seen from the player's code, two uses of one missing operator in the
        // library (pair's < compares `first` twice) are one problem, and so is
        // the same mistake in two instances of a template.
        const bool in_instance = fn != nullptr && functions[fn->function].instance;
        sink.report(std::move(d), in_library || in_instance);
    }

    /// The symbol of a name that stands for `type` (an alias, a template's
    /// parameter): with a class come its own names (`Period::num`).
    [[nodiscard]] Symbol type_symbol(TypeRef type) const {
        Symbol symbol;
        symbol.kind = SymbolKind::Type;
        symbol.type = types.plain(type);
        symbol.is_const = types.is_const(type);
        if (types.is_record(symbol.type)) {
            symbol.scope = types.record(symbol.type).statics;
        }
        return symbol;
    }

    /// False, after reporting E0304, if `symbol` is a library name that a later
    /// standard introduced and the player's code (not the prelude) uses it.
    bool allow_library_name(const Symbol* symbol, SourceRange range, std::string_view name) {
        if (symbol == nullptr || !symbol->since || library_depth > 0 || options.standard >= *symbol->since) {
            return true;
        }
        report(
            detail::DiagnosticFactory::library_requires_standard(range, "std::" + std::string(name), *symbol->since));
        return false;
    }

    /// Reports that templates need one another without end (E0243) and gives up:
    /// nothing that follows is bound or reported. `user` is the player's function
    /// that asks for one more, at `range`: it names the error if it was made from
    /// a template; else the class or function it asks for, `name`, does.
    void give_up(SourceRange range, std::uint32_t user, const std::string& name) {
        if (gave_up()) {
            return;
        }
        const std::string& endless = functions[user].instance ? functions[user].name : name;
        const auto args = endless.starts_with("operator") ? std::string::npos : endless.find('<');
        const int muted = sink.suspend_mute();
        report(detail::DiagnosticFactory::template_too_deep(range, endless.substr(0, args)));
        sink.resume_mute(muted);
        sink.close();
    }
    /// True after give_up().
    [[nodiscard]] bool gave_up() const noexcept { return sink.closed(); }

    /// The class whose names and private members the code being bound can use as its own: that of the
    /// member function, or the one that a friend function is written in.
    [[nodiscard]] std::optional<std::uint32_t> class_around() const {
        if (fn == nullptr) {
            return std::nullopt;
        }
        return fn->record ? fn->record : functions[fn->function].written_in;
    }

    /// The player's function whose body is being bound (0: none, the script); inside
    /// the library, the one that uses it.
    [[nodiscard]] std::uint32_t player_function() const {
        if (library_depth > 0) {
            return library_user;
        }
        return fn != nullptr ? fn->function : 0;
    }

    /// Cells in the current function's frame.
    [[nodiscard]] std::uint32_t allocate_local(std::uint32_t cells) const { return fn->frame.allocate(cells); }

    /// What the host exposes.
    const HostRegistry& host;
    /// Standard and locked features.
    const Options& options;
    /// Collects diagnostics (see report()).
    detail::DiagnosticSink sink;
    /// The type table, shared with the bound program.
    std::shared_ptr<TypeTable> types_ptr;
    /// `*types_ptr`.
    TypeTable& types;
    /// Questions about base classes.
    ClassHierarchy hierarchy;
    /// The conversions C++ applies on its own.
    ImplicitConversions conversions;
    /// Evaluates constant expressions.
    ConstEvaluator constants;
    /// Decides which language features may be used.
    FeatureGate features;
    /// The scopes visible at the current point.
    SymbolTable symbols;
    std::deque<FunctionInfo> functions;  ///< [0] is the script (a deque: references stay valid)
    /// The program being built.
    BoundProgram program;
    /// Runs constexpr functions at compile time.
    ConstexprInterpreter interpreter;
    /// The function whose body is being bound; null outside functions.
    FunctionContext* fn = nullptr;
    /// The script, whatever is being bound: what runs before it uses cells of its frame.
    FunctionContext* script = nullptr;
    std::set<std::uint32_t> called;  ///< user functions some call targets (undefined ones are errors)
    int nesting = 0;                 ///< constructs being bound inside one another (see Nesting)
    int unevaluated = 0;             ///< > 0 in `sizeof` and `decltype`: what they name is not run
    int library_depth = 0;           ///< > 0 while binding the standard library prelude
    SourceRange library_site;        ///< the player's code that caused the current library binding
    /// The library template instance that code used ("std::sort<P>"), if any.
    std::string library_entry;
    /// The player's function that code is in (0: the script).
    std::uint32_t library_user = 0;
    /// While binding an implicit member function (no lines of its own): the
    /// player's code that needed it, where its errors are reported.
    SourceRange implicit_site;

    /// Binds expressions.
    ExpressionBinder* expressions = nullptr;
    /// Binds statements.
    StatementBinder* statements = nullptr;
    /// Binds declarations.
    DeclarationBinder* declarations = nullptr;
    /// Lowers initialization.
    InitializerBinder* initializers = nullptr;
    /// Resolves written types.
    TypeResolver* type_resolver = nullptr;
    /// Picks overloads.
    OverloadResolver* overloads = nullptr;
    /// Binds function bodies on first use.
    PendingBodies* bodies = nullptr;
    /// Instantiates templates.
    TemplateEngine* templates = nullptr;
};

}  // namespace cppi::sema
