/// @file Analyzer.cpp
/// @brief Implementation of Analyzer.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/Analyzer.hpp"

#include "library/LibraryStandards.hpp"
#include "sema/AnalysisContext.hpp"
#include "sema/DeclarationBinder.hpp"
#include "sema/ExpressionBinder.hpp"
#include "sema/InitializerBinder.hpp"
#include "sema/LibraryScope.hpp"
#include "sema/OverloadResolver.hpp"
#include "sema/PendingBodies.hpp"
#include "sema/StatementBinder.hpp"
#include "sema/TemplateEngine.hpp"
#include "sema/TypeResolver.hpp"

#include <iterator>
#include <utility>
#include <vector>

namespace cppi::sema {

namespace {

/// `symbol` came with the standard `since` and, if it is a namespace, so did all that is in it.
void date(Symbol& symbol, std::optional<Standard> since) {
    symbol.since = since;
    if (symbol.kind == SymbolKind::Namespace) {
        for (const auto& entry : symbol.scope->symbols()) {
            date(*symbol.scope->find(entry.first), since);
        }
    }
}

}  // namespace

AnalysisResult Analyzer::analyze(const ast::TranslationUnit& unit,
                                 const std::vector<const ast::TranslationUnit*>& library) const {
    AnalysisResult result;
    AnalysisContext ctx(host_, options_, result.diagnostics);

    TypeResolver type_resolver(ctx);
    ExpressionBinder expressions(ctx);
    InitializerBinder initializers(ctx);
    OverloadResolver overloads(ctx);
    StatementBinder statements(ctx);
    DeclarationBinder declarations(ctx);
    TemplateEngine templates(ctx);
    PendingBodies bodies(ctx);
    ctx.type_resolver = &type_resolver;
    ctx.expressions = &expressions;
    ctx.initializers = &initializers;
    ctx.overloads = &overloads;
    ctx.statements = &statements;
    ctx.declarations = &declarations;
    ctx.templates = &templates;
    ctx.bodies = &bodies;
    ctx.interpreter.before_call([&bodies](std::uint32_t function) { bodies.define(function); });

    // Function 0 is the script: the top-level statements, in order.
    FunctionInfo script;
    script.name = "<script>";
    script.display = "<script>";
    script.return_type = TypeTable::kVoid;
    script.defined = true;
    declarations.add_function(std::move(script));
    ctx.program.functions.front().is_script = true;

    FunctionContext script_ctx;
    ctx.fn = &script_ctx;
    ctx.script = &script_ctx;
    declarations.register_host();

    BBlock body;
    std::vector<BStmt>* out = &body.statements;
    if (!library.empty()) {
        const LibraryScope scope(ctx, SourceRange{});
        for (const ast::TranslationUnit* part : library) {
            for (const auto& statement : part->statements) {
                statements.bind(statement, out);
            }
        }
        for (BStmt& statement : body.statements) {
            statement.library = true;
        }
        ctx.program.threads = ctx.symbols.lookup_qualified({"std"}, "thread") != nullptr;
        // Library names newer than C++98 remember their standard (E0304).
        if (Scope* std_scope = ctx.symbols.find_namespace({"std"})) {
            for (const std::string& name : library::names()) {
                if (Symbol* symbol = std_scope->find(name)) {
                    date(*symbol, library::standard_of(name));
                }
            }
        }
    }
    for (const auto& statement : unit.statements) {
        statements.bind(statement, out);
    }
    bodies.finish();
    declarations.finish(*out);

    BoundFunction& bound = ctx.program.functions.front();
    bound.body = std::move(body);
    bound.body.cleanup = declarations.global_cleanup();
    bound.frame_cells = script_ctx.frame.size();
    bound.released = std::move(script_ctx.released);
    bound.defined = true;

    result.program = std::move(ctx.program);
    result.program.types = ctx.types_ptr;
    return result;
}

}  // namespace cppi::sema
