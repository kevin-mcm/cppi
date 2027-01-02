# Diagnostics catalog

Reference for whoever translates the game's messages. **Codes and keys are stable**: they are never renumbered or reused. Arguments in `[brackets]` are optional.

Each diagnostic also carries a severity (`error`, `warning`, `note`) and a range in the code (line and column, 1-based, columns in UTF-8 bytes).

## 1xx · Syntax

| Code | Key | Arguments | When |
|---|---|---|---|
| E0100 | `syntax-error` | — | The text is not valid C++. |
| E0101 | `missing-token` | `token`, [`line`] | A symbol is missing, for example `;`, `)` or `}`. The range is empty and sits right after the last token before it. `line` is set when the token belongs at the end of that line (`int a = 5` ⏎ → "missing ';' at the end of line 1"). |
| E0102 | `nesting-too-deep` | `limit` | Expressions nested more than `limit` levels deep. |
| E0103 | `unknown-directive` | `name`, `[suggestion]` | A `#` line that is not a directive: `#defin SIZE 3`. |
| E0104 | `invalid-directive` | `directive` | A directive with something missing or out of place: `#define` without a name, a `#` or `##` that the macro cannot use, `#if` with a condition that cannot be computed. |
| E0105 | `unterminated-conditional` | `directive` | An `#if`, `#ifdef` or `#ifndef` without its `#endif`. |
| E0106 | `unmatched-directive` | `directive` | An `#else`, `#elif` or `#endif` without its `#if`. |
| E0107 | `unclosed-macro-call` | `macro` | The `)` that ends the arguments of a macro is missing. |
| E0108 | `directive-message` | `[message]` | The program's own message: `#error` (an error) or `#warning` (a *warning*). |
| E0109 | `invalid-paste` | `left`, `right` | `##` joins two pieces that do not make one: `+` and `/`. |
| E0110 | `expansion-too-large` | `limit` | The macros of the program write more than `limit` pieces of code. |
| E0111 | `expanded-from` | `macro`, `text` | *Note* after a mistake in the code that a macro wrote: what the macro became (`'SIZE' becomes: 5;`). |
| E0112 | `unknown-escape` | `escape` | *Warning*: a text or a character has a backslash before something that gives it no meaning, `"_/\_"`. The backslash is lost: `\\` writes one. |

A mistake in the code that a macro wrote is reported where the macro is used.

## 2xx · Semantics

| Code | Key | Arguments | When |
|---|---|---|---|
| E0200 | `unknown-function` | `name`, `[suggestion]` | A function that does not exist is called. |
| E0201 | `unknown-identifier` | `name`, `[suggestion]` | A name that does not exist is used. |
| E0202 | `argument-count-mismatch` | `function`, `expected`, `actual` | Wrong number of arguments. |
| E0203 | `argument-type-mismatch` | `function`, `index`, `expected`, `actual` | An argument has the wrong type. `index` starts at 1. |
| E0204 | `not-callable` | `name` | Something that is not a function is called (`East()`). |
| E0205 | `integer-out-of-range` | `literal` | A number does not fit in 64 bits, or the value of an enumerator in the type of its enum. |
| E0206 | `function-not-called` | `name` | A function is used without `()`. *Warning* if it is a statement (`harvest;`), error if it is a value. |
| E0207 | `expression-has-no-effect` | — | *Warning*: a statement that does nothing (`42;`). |
| E0208 | `redefinition` | `name` | A name is declared twice in the same scope. |
| E0209 | `not-assignable` | `[name]` | Assigning to something that is not a modifiable lvalue (a constant, a literal, a `const` object). |
| E0210 | `invalid-operands` | `op`, `left`, `[right]` | An operator does not accept those types (`"a" * 2`). |
| E0211 | `cannot-convert` | `from`, `to` | No conversion between the two types. |
| E0212 | `misplaced-jump` | `statement` | `break` or `continue` outside a loop (or `switch`). |
| E0213 | `return-type-mismatch` | `function`, `expected`, `actual` | `return` with a value of the wrong type, or without a value. |
| E0214 | `unknown-type` | `name`, `[suggestion]` | A type name that does not exist. |
| E0215 | `invalid-array-size` | `[size]` | Array size that is zero, negative or too large. |
| E0216 | `not-constant` | — | A constant expression is required (array size, `case` label, template argument). |
| E0217 | `duplicate-case` | `value` | Two `case` labels with the same value. |
| E0218 | `no-member` | `type`, `member`, `[suggestion]` | The class has no member with that name. |
| E0219 | `not-subscriptable` | `type` | `[]` on something that is not an array, pointer or class with `operator[]`. |
| E0220 | `too-many-initializers` | `expected`, `actual` | More values in `{...}` than elements. |
| E0221 | `uninitialized-const` | `name` | A `const` variable without a value. |
| E0222 | `missing-return` | `function` | *Warning*: a non-`void` function can end without `return`. |
| E0223 | `inaccessible-member` | `member`, `class`, `access` | Using a `private` or `protected` member from outside. `access` is `private` or `protected`. |
| E0224 | `ambiguous-name` | `name` | The name is found in more than one base class. |
| E0225 | `abstract-class` | `class`, `[function]` | Creating an object of a class with pure virtual functions; `function` is one of them. |
| E0226 | `no-matching-function` | `function`, `arguments` | No overload accepts those arguments. `arguments` is a list of types (`int, double`). |
| E0227 | `static-assertion-failed` | `[message]` | A `static_assert` is false. |
| E0228 | `assignment-in-condition` | — | *Warning*: `if (x = 1)`; probably `==` was meant. |
| E0229 | `reference-needs-lvalue` | `type` | Binding a non-`const` reference to a temporary. |
| E0230 | `unsupported-type` | `name` | A type (or use of a type) this version does not support yet. |
| E0231 | `declaration-not-allowed` | `construct` | A declaration that cannot appear there (e.g. a function inside another). |
| E0232 | `no-default-constructor` | `class` | An object is created without arguments but the class has no default constructor. |
| E0233 | `nothing-to-override` | `function` | `override` on a function that does not override a virtual one. |
| E0234 | `template-deduction` | `function` | The template arguments cannot be deduced from the call. |
| E0235 | `ambiguous-call` | `function`, `arguments` | Two or more overloads match equally well. |
| E0236 | `undefined-function` | `function` | A function is declared and called but never defined. |
| E0237 | `deleted-function` | `function`, `[member]` | Calling a function declared `= delete` (e.g. copying a `unique_ptr`), or copying an object whose class has no copy: `member` is then its first member (or base class) that cannot be copied. It is reported where the copy is made: having such a member is fine. |
| E0238 | `constraints-not-satisfied` | `function`, `[constraint]` | The template arguments do not satisfy a concept (`Number<std::string>`) or a `requires` clause (`constraint` = `requires-clause`). |
| E0239 | `no-operator` | `op`, `type` | An operator is used on a class that has none for those operands (`a < b` with `struct P { int x; };`, or `std::sort` of a `std::vector<P>` without a comparator). `op` is `<`, `==`..., `type` the class. Inside the standard library it is reported at the player's call, followed by E0240. |
| E0240 | `instantiated-from` | `function` | *Note* after an error inside the standard library: the library function (`std::sort<pair<int, int>>`) the player's code at this location used. |
| E0241 | `narrowing` | `from`, `to` | A conversion inside braces that may lose information, which C++11 forbids: `int{2.5}`, `int a[] = {2.5};`, `std::vector<int> v = {1.5};`. From a floating type to an integer always, and between integer types or to a floating type unless the value is a constant that fits. Not before C++11. |
| E0242 | `designator-order` | `member` | A C++20 designated initializer out of place: `{.y = 2, .x = 5}` (not in declaration order), `{.x = 1, .x = 2}` (repeated), or `{.x = 1, 2}` (some elements designated and some not). `member` is the designator. A designator naming no member is E0218. |
| E0243 | `template-too-deep` | `template` | The instances of a template need one another without end (`template <class T> int g(T t) { Box<T> b; return g(b); }`), or too many: more than 1024 one after another, more than 10000 in all, or types more than 128 deep one inside another (`Box<Box<Box<int>>>` is 3 deep). The case that stops it is probably missing. With `auto` as the return type, which is known only after binding the body, about 100 one inside another fit. It is reported where the template asks for the next one, and the analysis ends there. |
| E0244 | `unused-result` | `function` | *Warning*: the result of a `[[nodiscard]]` function, or of one that returns a `[[nodiscard]]` class, is not used (C++17). |
| E0245 | `deprecated-function` | `function`, `[reason]` | *Warning*: a call to a `[[deprecated("reason")]]` function (C++14). |
| E0246 | `not-polymorphic` | `class` | `dynamic_cast` from a class without virtual functions, whose objects do not know their class. |
| E0247 | `pack-not-expanded` | `name` | A pack (`Ts... args`, C++11) used without the `...` that repeats what uses it: `f(args)` instead of `f(args...)`. |
| E0248 | `nothing-to-expand` | | `...` after something that names no pack: `f(x...)`, when `x` is one variable. |
| E0249 | `pack-sizes-differ` | `first`, `second` | Two packs that are repeated together, `f(as, bs)...`, have a different number of elements. |
| E0250 | `empty-fold` | `op` | A fold (C++17) of a pack without elements, `(args + ...)`: only `&&`, `\|\|` and `,` have a value for that. With a first value, `(0 + ... + args)`, it works with any number. |

## 3xx · Language features

| Code | Key | Arguments | When |
|---|---|---|---|
| E0300 | `feature-locked` | `feature` | The game has not unlocked that feature yet. |
| E0301 | `feature-requires-standard` | `feature`, `required`, `current` | The feature belongs to a later standard. |
| E0302 | `feature-not-implemented` | `feature` | Allowed, but this version of the interpreter cannot run it yet. |
| E0303 | `unsupported-syntax` | `construct` | A construct that does not match any known feature. |
| E0304 | `library-requires-standard` | `name`, `standard` | A library name (or a member of a library class, as `std::optional::and_then`) that a later standard introduced: `std::optional` at C++14. `name` includes `std::`; `standard` is the one that introduced it. |

`feature` is a stable feature key:

| Key | Standard | | Key | Standard |
|---|---|---|---|---|
| `function-calls` | C++98 | | `auto` | C++11 |
| `variables` | C++98 | | `range-for` | C++11 |
| `operators` | C++98 | | `lambdas` | C++11 |
| `conditionals` | C++98 | | `nullptr` | C++11 |
| `loops` | C++98 | | `enum-class` | C++11 |
| `blocks` | C++98 | | `static-assert` | C++11 |
| `user-functions` | C++98 | | `constexpr` | C++11 |
| `arrays` | C++98 | | `type-aliases` | C++11 |
| `strings` | C++98 | | `binary-literals` | C++14 |
| `floating-point` | C++98 | | `digit-separators` | C++14 |
| `structs` | C++98 | | `structured-bindings` | C++17 |
| `classes` | C++98 | | `if-constexpr` | C++17 |
| `inheritance` | C++98 | | `concepts` | C++20 |
| `enums` | C++98 | | `coroutines` | C++20 |
| `pointers` | C++98 | | `modules` | C++20 |
| `references` | C++98 | | `delegating-constructors` | C++11 |
| `templates` | C++98 | | `initializer-lists` | C++11 |
| `namespaces` | C++98 | | `designated-initializers` | C++20 |
| `exceptions` | C++98 | | `three-way-comparison` | C++20 |
| `preprocessor` | C++98 | | `consteval` | C++20 |
| `variadic-macros` | C++11 | | `lambda-copies-this` | C++17 |
| `va-opt` | C++20 | | `class-template-deduction` | C++17 |
| `elifdef` | C++23 | | `multidimensional-subscript` | C++23 |
| `user-defined-literals` | C++11 | | `inherited-constructors` | C++11 |
| `friends` | C++98 | | `attributes` | C++11 |
| `static-locals` | C++98 | | `variable-templates` | C++14 |
| `template-specialization` | C++98 | | `if-initializers` | C++17 |
| `dynamic-cast` | C++98 | | `fold-expressions` | C++17 |
| `unions` | C++98 | | `nested-namespaces` | C++17 |
| `variadic-templates` | C++11 | | `using-enum` | C++20 |
| `decltype` | C++11 | | `template-lambdas` | C++20 |
| `trailing-return-types` | C++11 | | `constinit` | C++20 |
| `raw-strings` | C++11 | | | |

`concepts` also covers constrained template parameters (`template <Number T>`) and `auto` parameters of functions (`void f(auto x)`), which are C++20 abbreviated templates. `coroutines` (`co_return`) and `unions` are recognized but not implemented yet, and `modules` is only a key for now. `preprocessor` is every directive but `#include`, which only brings the macros of its header (`assert`, `INT_MAX`): the library is there without it.

## 4xx · Execution

| Code | Key | Arguments | When |
|---|---|---|---|
| E0400 | `budget-exhausted` | `budget` | The next action would exceed the operation budget. |
| E0401 | `host-error` | `function`, `error`, `detail` | A game function failed (`HostCall::fail`). `error` is a game-defined code; `4294967295` indicates an exception or an invalid return value from the host. |
| E0402 | `stack-overflow` | `depth` | Calls nested deeper than `RunOptions::max_call_depth` (runaway recursion). |
| E0403 | `out-of-memory` | `cells` | The program asked for more memory than the interpreter allows. |
| E0404 | `uncaught-exception` | `type`, `[what]` | An exception nobody caught; `what` is the message of a `std::exception`. Reported at the `throw`. |
| E0405 | `exception-during-unwind` | `type` | An exception was thrown while another one was still unwinding (e.g. from a destructor). |
| E0406 | `no-active-exception` | — | `throw;` with no exception being handled. |
| E0407 | `internal-error` | `what` | A bug in cppi, not in the program (e.g. `operand stack underflow`): the run stops instead of misbehaving. Please report it. |
| E0408 | `assertion-failed` | `condition` | An `assert` whose condition is false. `condition` is the code between its parentheses. |
| E0409 | `deadlock` | — | Every thread waits and none can go on. An E0410 follows for each one. |
| E0410 | `waiting-thread` | `thread`, [`name`, `owner`], [`target`], [`condition`] | *Note*: what `thread` waits for. `name` is a lock that the thread `owner` has; `target`, a thread that has to end; `condition`, a condition variable that somebody has to notify. |
| E0411 | `thread-not-joined` | — | A `std::thread` is destroyed without `join()` or `detach()`. |

Threads are numbers: 1 is `main`, and the others follow in the order they start.

## 5xx · Undefined behavior

In real C++ these would silently corrupt the program or crash it; here they stop it with an explanation, at the exact line. The run ends with status `RuntimeError`. Use `cppi::is_undefined_behavior(code)` to tell them apart.

| Code | Key | Arguments | When |
|---|---|---|---|
| E0500 | `division-by-zero` | — | `x / 0` or `x % 0`. |
| E0501 | `integer-overflow` | `type` | A signed integer operation does not fit its type. |
| E0502 | `uninitialized-read` | `[name]` | Reading a variable that was never given a value. |
| E0503 | `out-of-bounds` | `index`, `size` | Array, `vector` or `string` index outside `[0, size)`. |
| E0504 | `null-dereference` | — | Using a null pointer (`*p`, `p->x`). |
| E0505 | `use-after-free` | — | Using memory after `delete`. |
| E0506 | `double-free` | — | `delete` twice on the same memory. |
| E0507 | `invalid-delete` | — | `delete` on memory that did not come from `new` (or `delete` vs `delete[]` mismatch). |
| E0508 | `flow-off-end` | `function` | A non-`void` function reached its end without `return`. |
| E0509 | `invalid-shift` | `amount` | Shifting by a negative amount or by at least the width of the type. |
| E0510 | `memory-leak` | `count` | *Warning* at the end of the run: `count` blocks from `new` were never deleted. |
| E0511 | `pure-virtual-call` | `function` | A pure virtual function is called (from a constructor or destructor). |
| E0512 | `invalid-pointer` | — | Using a pointer outside the object it points into, or to a local variable of a function that already returned. |
| E0513 | `bad-access` | `what` | `*opt` on an empty `std::optional` (`what` = `std::optional`), or `*e` on a `std::expected` holding an error (`what` = `std::expected`). `opt.value()` and `e.value()` throw `std::bad_optional_access` and `std::bad_expected_access` instead. |
| E0514 | `data-race` | `[name]`, `thread`, `other` | Two threads use the same memory at once, and one of them changes it. `thread` is the one that stops and `name`, the variable. An E0515 follows. |
| E0515 | `racing-access` | `thread` | *Note* of a data race: where the other thread used it. |
| E0516 | `mutex-not-owned` | — | A mutex is unlocked by a thread that does not hold it. |

## Translation example

Templates from `tools/cppi-run/EnglishCatalog.cpp` and `tools/cppi-run/SpanishCatalog.cpp`:

| Key | Spanish | English |
|---|---|---|
| `feature-locked` | Aún no desbloqueaste {feature} | You haven't unlocked {feature} yet |
| `feature-requires-standard` | Para usar {feature} necesitas {required} (estás usando {current}) | Using {feature} requires {required} (you are using {current}) |
| `library-requires-standard` | '{name}' es de {standard}; este programa se compila con un estándar anterior | '{name}' is from {standard}; this program is compiled as an earlier standard |
| `unknown-function` | No existe ninguna función llamada '{name}' | There is no function called '{name}' |
