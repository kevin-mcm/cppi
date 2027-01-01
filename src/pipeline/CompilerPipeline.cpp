/// @file CompilerPipeline.cpp
/// @brief Implementation of CompilerPipeline.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "pipeline/CompilerPipeline.hpp"

#include "codegen/CodeGenerator.hpp"
#include "library/Prelude.hpp"
#include "parse/Parser.hpp"
#include "parse/Preprocessor.hpp"
#include "sema/Analyzer.hpp"

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

namespace cppi::detail {

CompilerOutput CompilerPipeline::compile(std::string_view source) const {
    // Creating a tree-sitter parser is cheap but not free; reuse one per thread.
    thread_local parse::Parser parser;
    // The standard library is parsed once per thread and shared by every compile.
    thread_local const parse::ParseResult prelude = parser.parse(library::Prelude::source());

    CompilerOutput output;
    const auto prepared = parse::Preprocessor(options_).process(source);
    output.diagnostics = prepared.diagnostics;  // warnings travel with a successful compile too
    if (!prepared.ok()) {
        return output;
    }
    const auto report = [&](std::vector<Diagnostic> found) {
        prepared.map.explain(found, source, prepared.text);
        std::ranges::move(found, std::back_inserter(output.diagnostics));
    };
    auto parsed = parser.parse(prepared.text, prepared.map);
    if (!parsed.ok()) {
        report(std::move(parsed.diagnostics));
        return output;
    }

    std::vector<const ast::TranslationUnit*> parts{&prelude.unit};
    if (library::Prelude::needs_concurrency(prepared.text)) {
        thread_local const parse::ParseResult concurrency = parser.parse(library::Prelude::concurrency());
        parts.push_back(&concurrency.unit);
    }
    auto analysis = sema::Analyzer(*host_, options_).analyze(parsed.unit, parts);
    const bool has_errors = analysis.has_errors();
    report(std::move(analysis.diagnostics));
    if (has_errors) {
        return output;
    }

    output.program = CodeGenerator::generate(analysis.program, host_);
    return output;
}

}  // namespace cppi::detail
