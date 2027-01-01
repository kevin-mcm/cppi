# 0012. A preprocessor of its own, before the parser

**Status:** Accepted

## Context

Until now `#define`, `#if` and the rest were recognized and reported as not implemented (E0302), and `#include` was accepted and ignored. Macros are part of the C++ that people find in any program: constants of old code, include guards, `assert`, `NDEBUG`, a `#if __cplusplus >= 201703L` around something newer.

tree-sitter does not help here. It parses directives as if they were statements and never replaces a macro, so `#define REPEAT(n) for (int i = 0; i < (n); ++i)` followed by `REPEAT(3) { … }` is a syntax error for it, and a macro that opens a brace breaks the tree of the whole program. A macro can be any sequence of pieces of code, not an expression or a statement: replacing them in the AST cannot work in general.

On the other hand, cppi has to point at the exact place of a mistake in what the player wrote. A preprocessor that returned only text would lose it: after one macro in a line, every column behind it is another.

## Decision

`parse::Preprocessor` works on the text, as in a compiler, and tree-sitter reads what it returns:

- `PpLexer` cuts the program into preprocessing tokens, `MacroExpander` replaces the macros with the algorithm of the standard (hide sets, arguments expanded before they are put in place, `#`, `##`, `__VA_ARGS__` and `__VA_OPT__`), and `ConditionEvaluator` computes the conditions of `#if` in 64 bits.
- **Each line of the result is the same line of the program.** Directives and the code that `#if` leaves out become empty lines, and a macro call in several lines leaves what it writes in the first one. So lines never need to be translated.
- **A `SourceMap` keeps the columns** of the lines that macros change: which bytes are a copy of the program, and which ones a macro wrote. A mistake in the code that a macro wrote is reported where the macro is used, with a note that shows what it became (E0111 `expanded-from`).
- A program without `#` and without names such as `__LINE__` goes straight to the parser: it costs nothing.
- **Headers bring their macros only.** The library is there without including anything ([ADR 0008](0008-standard-library-prelude.md)), so `library::Headers` has the macros of `<cassert>`, `<climits>`, `<cfloat>` and `<cstdlib>`, and the standard of each header, for `__has_include`.
- `assert` is a function of cppi's own behind a macro: when it fails, the program stops with E0408 `assertion-failed`, which carries the condition.
- The features `variadic-macros` (C++11), `va-opt` (C++20) and `elifdef` (C++23) are apart from `preprocessor`, so each one asks for its standard.
- What macros can write is limited (E0110): a few lines of macros that double one another would fill the memory.

## Consequences

- Macros can be any part of the code, and their mistakes are explained: `#define SIZE 5;` and `int rows[SIZE];` point at `SIZE` and say that it becomes `5;`.
- The expansion was compared with GCC's preprocessor on thousands of random programs, and the conditions on thousands of random expressions: they agree.
- It does not do all that a compiler does. `__DATE__`, `__TIME__` and digraphs do not exist, an argument used only inside a `__VA_OPT__` that is left out is not expanded, and an unknown directive inside code that `#if` leaves out is not reported.
- There are no files: an `#include` of anything else is accepted and does nothing, as `#pragma`.
- The code generator and the virtual machine know nothing about macros.
