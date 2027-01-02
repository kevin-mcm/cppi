# Roadmap

Each phase delivers something that works end to end, with tests, and unlocks new levels in the game.

## ✅ Phase 0: project foundations

Conan 2, CMake with presets, GoogleTest, Google Benchmark, libFuzzer, clang-format, clang-tidy, sanitizers, coverage, and GitHub Actions for Linux, macOS, Windows, Android, and iOS.

## ✅ Phase 1: "hello, automaton"

- Call statements in script mode: `harvest(); move(East);`
- Functions and enums registered by the host (fluent builder).
- Integer literals (decimal, octal, hexadecimal; binary and digit separators with C++14) and booleans.
- Nested calls and C++ implicit conversions (`bool`/enum → `int`, `int`/enum → `bool`).
- Operation budget with a cost model.
- Diagnostics with codes and "did you mean...?" suggestions.
- Recognition of every feature from C++98 to C++20 to explain why something is not accepted.
- Step-by-step execution and observers.
- `cppi-run` with a simulated farm and messages in Spanish and English.

## ✅ Phase 2: basic logic

- Variables of every integer type (`bool`, `char`, `signed`/`unsigned char`, `short`, `int`, `long`, `long long` and their `unsigned` forms), `float` and `double`, `const`, assignment, and block scope. Literals get their standard types (`1u`, `0xFFFFFFFF`, `5000000000`), signed and unsigned values mix with the usual C++ conversions, and unsigned arithmetic wraps around.
- Arithmetic, bitwise, comparison, logical (short-circuiting), compound assignment, increment/decrement, comma and conditional operators.
- `if`/`else`, `while`, `do`/`while`, `for`, `break`, `continue`.
- Uninitialized reads and integer overflow are detected at run time (E0502, E0501).

## ✅ Phase 3: structure

- Player-defined functions, overloading, default arguments, recursion with a depth limit (E0402).
- Fixed-size and multidimensional arrays with bounds checking (E0503).
- Pointers (with pointer arithmetic checked against the object they point into), references, `new`/`delete` with leak detection (E0510).
- `struct`, `switch`, `enum` and `enum class`, `typedef`/`using`, namespaces, `static_assert`, `constexpr` variables and `constexpr` functions evaluated at compile time (loops, locals and recursion included).
- Script mode coexists with `int main()`: top-level declarations are globals and `main` runs after the loose statements.

## ✅ Phase 4: teaching tools

- Debugger API: breakpoints by line, `step_line()`, call stack with the variables of every frame, globals (`Execution`).
- Undefined behavior as a mechanic: E05xx diagnostics with an explanation and the name of the variable involved.
- `ProgramCache`: compiled programs keyed by source, rules and host registry (LRU, thread-safe).
- `std::cout` output, captured in `RunResult::output`.

## ✅ Phase 5: object-oriented C++98

- Classes with access control, constructors (member initializer lists, delegating constructors), static data members and static member functions, destructors (run at end of scope, on `delete`, and for temporaries), implicit and user-defined copy constructor and `operator=`.
- Operator overloading (member and free functions, found by argument-dependent lookup), conversion operators, `operator->`, `operator[]`, `operator()`.
- Single, multiple and virtual inheritance (including the diamond), virtual functions, pure virtual functions and abstract classes, `override`/`final`.
- Class and function templates with deduction, default template arguments, and member function templates; specializations, full and partial, and members defined outside their class.
- `friend`, types inside classes, `static` variables of a function, and `dynamic_cast`.
- Exceptions: `throw`, `try`/`catch` by type, by base class and `catch (...)`, `throw;`, destructors run while unwinding, uncaught exceptions explained (E0404).

## ✅ Standard library

Written in C++ and compiled together with the player's code (see [ADR 0008](adr/0008-standard-library-prelude.md)). What nearly every program uses goes with all of them; the rest, only with those that name it.

- **Containers:** `std::vector`, `std::array`, `std::list`, `std::deque`, `std::set` and `std::map` with their `multi` and `unordered` versions, `std::queue`, `std::stack`, `std::priority_queue`, `std::span` and `std::initializer_list`. Their iterators work with `for`, the algorithms and `<iterator>`.
- **Texts:** `std::string`, `std::string_view`, `std::to_string`, `std::stoi` and its family, `std::stringstream`, `std::cout` with `<iomanip>` and the flags of a stream, `std::format`, `std::print`, and `std::formatter` for a class.
- **Values:** `std::pair`, `std::tuple` (up to four elements), `std::optional`, `std::variant` (up to four alternatives), `std::any`, `std::expected`.
- **Algorithms and functions:** `<algorithm>`, `<numeric>`, the operators of `<functional>`, `std::function`, `std::invoke`, `std::ref`, `std::hash`.
- **Memory:** `std::unique_ptr`, `std::shared_ptr`, `std::weak_ptr` and how they are made.
- **Mathematics and C:** `<cmath>`, `<cctype>`, `<cstring>`, `<cstdlib>`, `std::numeric_limits`, `std::numbers`.
- **Types:** `<type_traits>`, `<concepts>` and the concepts of iterators.
- **Exceptions:** `std::exception` and those that derive from it.

## ✅ Modern C++

- C++11: `auto`, `decltype`, lambdas (captures by value and by reference, `this` and `[*this]`), braced lists and `std::initializer_list`, `T{...}`, function pointers, constructor templates, range-for (arrays and classes with `begin`/`end`), `nullptr`, `enum class`, rvalue references and `std::move`, `= delete`/`= default`, `explicit`, delegating and inherited constructors, type aliases and their templates, templates with any number of arguments, `auto f() -> int`, raw strings, attributes (with a warning for `[[nodiscard]]` and another for `[[deprecated]]`).
- Non-type template parameters (`template <class T, int N>`).
- C++14: binary literals, digit separators, generic lambdas (`[](auto x)`), deduced return types (`auto f()`, `decltype(auto)`), templates of variables.
- C++17: structured bindings, `if constexpr` (the discarded branch is not compiled), `if` and `switch` with an initializer, fold expressions, `namespace a::b`, deduction guides, `inline` static members, `std::optional`, `std::variant`.
- C++23: multidimensional `operator[]` (`m[2, 3]`), `std::expected`, `std::optional::and_then`/`transform`/`or_else`, `std::to_underlying`.
- Objects that move: rvalue overloads, forwarding references and `std::forward`, containers that move their elements and build them in place (`emplace_back`).
- User-defined literals (C++11) and class templates without their `<...>` (C++17).
- Library names follow the standard: using a name newer than the program's standard is E0304.
- C++20: `operator<=>` and defaulted comparisons, designated initializers, `consteval`, `constinit`, `using enum`, lambdas with `<class T>`, concepts (`concept`, `requires` clauses and expressions, constrained template parameters, `Concept auto` parameters and abbreviated function templates, overloads ordered by constraints), with E0238 explaining which constraint failed.

## ✅ Preprocessor

`#define` and `#undef`, with and without arguments (`#`, `##`, `__VA_ARGS__`, `__VA_OPT__`), `#if` and its family, `#error`, `#warning`, and the macros of `<cassert>`, `<climits>`, `<cfloat>` and `<cstdlib>`. A mistake in the code that a macro wrote says what the macro became (see [ADR 0012](adr/0012-preprocessor.md)).

## ✅ Threads

- `std::thread` and `std::jthread`, `std::this_thread`, every mutex and lock, `std::call_once`, `std::condition_variable`, `std::atomic`, semaphores, `std::latch`, `std::barrier`, `std::stop_token` and `<chrono>`.
- Threads take turns on one machine, so a program does the same every time (see [ADR 0013](adr/0013-threads-by-turns.md)).
- Data races (E0514), deadlocks (E0409), threads that nobody joins (E0411) and mutexes unlocked by another thread (E0516) are explained.

## Next

- `std::async`, `std::future` and `std::promise`; `thread_local`.
- Pointers to data members, and `.*` and `->*`: for now `std::invoke`, `std::function` and `std::thread` take `&Class::function`.
- `std::variant` and `std::tuple` with more than four types.
- Ranges (`std::ranges` and the views), `std::cin`, `<random>`, regular expressions.
- `union`, `this` as a parameter and `if consteval` (C++23), `std::unreachable`.
- Objects in constants: `static_assert(name.size() == 5)` with a `constexpr std::string_view`.
- C++20 coroutines and modules.

## Known technical debt

- Host function overloading.
- Columns in characters as well as bytes (for editors that count characters).
- Thread tests on WebAssembly (requires building with pthreads).
