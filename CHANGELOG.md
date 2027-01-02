# Changelog

Format based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Versioning: [SemVer](https://semver.org/).

## [Unreleased]

## [1.2.0] - 2027-01-02

The rest of the everyday library, and the parts of the language that it needs.

### Added
- Containers: `std::set`, `std::multiset`, `std::multimap`, `std::unordered_map`, `std::unordered_set` and their `multi` versions, `std::list`, `std::deque` and `std::span` (C++20). `std::map` is now made of nodes: its elements do not move, and it has iterators, `find`, `lower_bound`, `try_emplace`, `merge` and the rest. `std::hash` can be specialized for a class.
- Texts: `std::string_view` (C++17) and the whole of `std::string` (`find`, `substr`, `replace`, `insert`, `starts_with`, `contains`...), `std::stoi` and its family, and `std::stringstream`.
- Writing: `std::format`, `std::print` and `std::println` with their format specifications and `std::formatter` for a class; `<iomanip>` and the flags of a stream (`std::setw`, `std::fixed`, `std::hex`, `std::boolalpha`...); `std::cerr` and `std::clog`, which write where `std::cout` does.
- Values: `std::any` (C++17), `std::weak_ptr`, `std::monostate`, `std::ignore`, `std::apply` and `std::make_optional`; `std::optional`, `std::tuple` and `std::variant` compare and change as they should, and `std::visit` can change the value.
- Algorithms: the rest of `<algorithm>` and `<numeric>` that works on iterators (`std::transform`, `std::copy_if`, `std::remove_if`, `std::unique`, `std::binary_search`, `std::set_union`, `std::next_permutation`, `std::clamp`, `std::gcd`, `std::reduce`...), `<iterator>` (`std::next`, `std::distance`, `std::back_inserter`, `std::ostream_iterator`...) and the operators of `<functional>` (`std::plus`, `std::logical_not`...).
- Mathematics and the functions of C: `<cmath>`, `<cctype>`, `<cstring>`, `<cstdlib>`, `std::numeric_limits` and `std::numbers` (C++20).
- Types: `<type_traits>` and the concepts of `<concepts>` and `<iterator>` that it lacked.
- Templates: any number of arguments (`class... Args`, feature `variadic-templates`) and `(args + ...)` (C++17, feature `fold-expressions`); specializations, full and partial (feature `template-specialization`); templates of variables (C++14, feature `variable-templates`); deduction guides; `auto` and types as values of a template; members defined outside their class.
- `decltype` and `decltype(auto)`, `auto f() -> int` (features `decltype` and `trailing-return-types`), templates of aliases and `[]<class T>(T x)` (C++20, feature `template-lambdas`).
- `friend` (feature `friends`), variables that a function keeps (`static int calls`, feature `static-locals`), `dynamic_cast` with `std::bad_cast` (feature `dynamic-cast`), constructors that a class inherits (feature `inherited-constructors`), and types inside classes.
- `if (int n = count(); n > 0)` and the same in a `switch` (C++17, feature `if-initializers`), `namespace farm::barn` (feature `nested-namespaces`), other names for a namespace, `using enum` (C++20, feature `using-enum`), `constinit` (feature `constinit`), raw texts (`R"(C:\new)"`, feature `raw-strings`).
- Attributes (C++11, feature `attributes`), with two warnings: E0244 `unused-result`, for the result of something `[[nodiscard]]` that nobody uses, and E0245 `deprecated-function`.
- `for (x : object)` takes any class with `begin()` and `end()`, or with functions of those names, and its iterators can be objects.
- New errors: E0246 `not-polymorphic`, and E0247 to E0250 about packs of arguments.
- Warning E0112 `unknown-escape`: `"\_"` is a text with a `_`, as for the other compilers, and was said to be a feature that does not work yet. `"\u00e9"` and `"\U0001F33E"` write a character by its number.
- The debugger shows the elements of every container.

### Changed
- The library is made of parts: a program only compiles those whose names it uses, and of their functions, those that it calls.
- A feature that a game does not lock can be used by its players, as always: lock the new ones in the levels that should not have them.
- The value of a `constexpr` or `constinit` variable is computed while the program is compiled, and costs nothing when it runs.
- A `constexpr` variable whose value is not known before the program runs gives E0216, also when a `constexpr` function makes it from a variable, and an object that holds a reference or something `const` cannot be assigned (E0237).
- A constructor marked `explicit` is no longer used to convert an argument or the value of `Box b = 3;`.
- Pointers are written as their address, and not as 1.
- `Execution::globals()` gives only the variables of the program, and not those of the library, such as `std::cout`.
- `using Base::name;` inside a class needs the feature `inheritance`, and not `namespaces`.
- `std::priority_queue` gives the elements of the same priority in the same order as libstdc++.

### Fixed
- An exception now destroys what was already built on its way: the members and bases of an object, the temporaries, and the memory of a `new` whose constructor throws. They gave false warnings of memory leaks (E0510).
- An object declared in the condition of an `if`, a `while` or a `switch` lives until its end. It was destroyed before the body.
- Objects given by a function are made in their place: they are not copied on `return`.
- Temporaries in the second part of `&&` and `||`, or on a side of `?:`, are destroyed only if they were made. They gave E0502.
- Two classes that own one another lose no destructor.
- A mistake inside the library is reported on the line of the program that caused it, also when the type was deduced.
- The sides of `?:` can be of different types if one becomes the other: a text and a `std::string`, or two classes derived from the same one.
- Constructors: `P b{a};` copies, `T()` starts at 0 with a defaulted constructor, and `std::pair{1, 2.5}` is an expression.
- Conversions: what becomes a class can be assigned to it, a reference takes what becomes its type, `const_cast` and `void*` work, and so do `short(x)`, `unsigned(x)` and `int()`. A `switch` takes an object that becomes a number.
- Templates: `f(const T*)` and `f(T*)`, `const T&`, `T&` and `T&&`, or one for arrays and one for anything are told apart; `i < n && v[i] > -1` is not a template; `auto` members can be used before they are bound; `static` member templates are called through their class; something `const` given to a `T&` of the library is taken as such.
- Lambdas that call another one that they captured, and `std::function` variables that call themselves.
- Pointers to functions that are members, that start without a value, or that return a reference.
- A `constexpr` function can return a reference or a pointer to something that changes.
- `<=` and `>=` between texts, and `<=>` between texts, `std::vector`, `std::pair` and `std::tuple`.
- `std::map::at` throws `std::out_of_range`.
- `std::function`, `std::make_unique` and `std::make_shared` take any number of arguments, and smart pointers and `std::function` take and compare with `nullptr`.

## [1.1.0] - 2027-01-01

Macros and threads.

### Added
- The preprocessor (feature `preprocessor`, which gave E0302):
  - `#define` and `#undef`, with and without arguments, `#` and `##`; `__VA_ARGS__` (C++11, feature `variadic-macros`) and `__VA_OPT__` (C++20, feature `va-opt`);
  - `#if`, `#ifdef`, `#ifndef`, `#elif`, `#else` and `#endif`, with `defined` and `__has_include`; `#elifdef` and `#elifndef` (C++23, feature `elifdef`);
  - `#error` and `#warning`, `__cplusplus`, `__LINE__` and `__FILE__`;
  - `assert` (and `NDEBUG`), and the macros of `<climits>`, `<cfloat>` and `<cstdlib>`;
  - a mistake in the code that a macro wrote is reported where the macro is used, with a note that shows what it became;
  - new diagnostics E0103 to E0111, and E0408 `assertion-failed`.
- Threads. They take turns on the real thread that runs the program, so it does the same every time, and the game needs no change (see [docs/adr/0013-threads-by-turns.md](docs/adr/0013-threads-by-turns.md)):
  - `std::thread` and `std::jthread`, `std::this_thread`, the mutexes and their locks, `std::call_once`, `std::condition_variable`, `std::atomic`, semaphores, `std::latch`, `std::barrier`, `std::stop_token`, `<chrono>`, `<ratio>` and `<system_error>`, each from its standard (E0304);
  - what goes wrong is explained: data races (E0514, with the note E0515), deadlocks (E0409, with a note E0410 for each thread), threads that nobody joins (E0411) and mutexes unlocked by another thread (E0516).
- Passing functions on: `std::invoke` (C++17), `std::ref` and `std::cref`; `&Class::function`, which those, `std::function` and `std::thread` call; and static member functions as pointers to functions.
- Objects that move: a `T&&` overload is chosen for what can be moved, and forwarding references keep what they are given (`std::forward`). Containers move their elements instead of copying them and take the ones that only move (`std::vector<std::unique_ptr<int>>`); `std::vector` has `emplace_back`, and queues and stacks have `emplace`.
- User-defined literals (C++11, feature `user-defined-literals`): `1.5_km`, and from the library `"text"s`, `100ms` and the rest.
- Class templates without their `<...>` (C++17, feature `class-template-deduction`): `std::pair p(1, 2.5);`.
- Classes name types (`typedef` and `using`) and have `mutable` members; `sizeof(Class)`; functions whose return type is `auto` can give an object; values of templates have defaults (`template <class T, int N = 3>`).
- Each release comes with the reference of the public API, `cppi-<version>-reference.tar.gz`, which [cppi's site](https://cppi-site.vercel.app/en/versions) shows.

### Changed
- A game that does not lock the feature `preprocessor` now lets its players use macros. Threads have no feature of their own: they are in the library from C++11.

### Fixed
- A static member function that returns an object wrote it over other variables.
- Lambdas:
  - one that captures by copy never destroyed what it held, which gave a false warning of a memory leak (E0510);
  - they see the types and the `using namespace` of the function around them (E0214), and use the private members of their class (E0223).
- `Guard lock(mutex);` is a variable inside a member function too. It gave E0231.
- A class can use what it inherits with `private`. It gave E0223.
- The default argument of a function means what it meant where it was written: `namespace farm { int twice(int n = size); }` gave E0201 when it was called from outside.
- An enumerator is found through its namespace (`farm::Crop::Corn`). It gave E0201.
- An operator that is a member does not hide the ones outside the class (E0203).
- A `const` map has `find`, and `std::accumulate` reads a `const` vector.
- `requires (sizeof(T) >= 4)`, with its parentheses, can hold. It never did (E0238).
- The functions of several namespaces in use add up as overloads. Only those of the first one counted, so `store(2.5)` could call a `store(int)`.

## [1.0.1] - 2026-12-31

### Fixed
- A class may hold something that cannot be copied, as in C++: `struct Barn { std::unique_ptr<int> hay; };`, a class derived from a noncopyable one, a lambda that captures a `unique_ptr`. It gave E0237 at line 0 even if nothing copied it. Now:
  - only copying it is an error (E0237), at the line that copies, and the new argument `member` says which member cannot be copied;
  - classes get the implicit move constructor and move assignment, so `Barn b = std::move(a);` moves each member;
  - `= default` works for moves, and a class with a move of its own has no implicit copies;
  - an `operator=` for another type (`operator=(int)`) no longer hides the implicit copy assignment: it gave E0203.
- `int b(twice(a));` is a variable, not a function, when `twice` or `a` is not a type: with a function, a template, a lambda or `std::move`, with subscripts (`twice(list[0])`), and with several variables in one line (`Barn a(n), b(twice(n));`). It gave E0231, or E0303 for several. `Barn b(Hay());` stays a function, as in C++.
- Templates that need one another without end (`template <class T> int g(T t) { Box<T> next; return g(next); }`) give the new E0243 `template-too-deep`, at the line that asks for the next one. They closed the program that uses cppi, or never finished compiling. The limits are in [docs/diagnostics.md](docs/diagnostics.md).
- The body of a template function is bound when something uses it, as in C++:
  - a concept that asks whether `f(a)` is valid no longer fails because of a mistake in the body of `f`;
  - long chains of instances (`sum<1000>()`) need no machine stack.
- The same mistake in several instances of a template is reported once.
- Every object of an array is initialized: `struct Cow { int milk = 7; };` gives 7 in `Cow a[3];` and in the elements that `Cow a[3] = {{1}};` leaves out, and constructors run in an array of arrays (`Hen h[2][2];`). Reading them gave E0502 or 0.

## [1.0.0] - 2026-11-22

The first stable release: from here on the public API follows SemVer.

### Added
- Multidimensional subscript (C++23, feature `multidimensional-subscript`): `int operator[](int r, int c) const` and `m[2, 3]`. Before C++23 the declaration gives E0301, and a comma inside `[]` keeps its old meaning (`a[0, 2]` is `a[2]`).
- C++23 library (`<expected>`, `<optional>`, `<utility>`):
  - `std::expected<T, E>` with `has_value`, `operator bool`, `value()` (throws `std::bad_expected_access<E>`), `error()`, `*e` (E0513 `bad-access`, `what=std::expected`, on an error) and `value_or`, and `std::unexpected<E>`;
  - `std::optional`'s `and_then`, `transform` and `or_else`;
  - `std::to_underlying(e)`;
  - all of them give E0304 below C++23.
- A function pointer can return a class (`P (*f)(int) = make;`). It gave E0303.
- `std::function<R(A...)>` (`<functional>`, up to three parameters): holds a lambda, a free function, a capturing lambda or a function object; copying it copies the callable; calling an empty one throws `std::bad_function_call`. A function type such as `int(int)` is accepted as a template argument, and a data member that is a function pointer can be called (`f_(3)`).
- Constructor templates: `template <class T> Wrapper(T x)`, deduced from the arguments in direct initialization, `new`, base initializers and implicit conversions (`Wrapper w = 5;`, `push_back(9)`); an ordinary constructor wins a tie. They gave E0303 `unsupported-syntax`.
- Function pointers:
  - `int (*f)(int) = twice;`, `&twice`, `auto g = twice;`;
  - calls through them (`f(3)`, `(*f)(3)`), comparisons with each other and with `nullptr`;
  - passing them to functions and to the algorithms (`std::count_if(b, e, even)`, a comparator for `std::sort`);
  - in an initialization, the pointer's type picks among overloads;
  - calling a null one gives E0504 `null-dereference`.
  - A function's name used as a value gave E0206 `function-not-called`.
- `std::tuple` of up to four elements (`<tuple>`):
  - `std::make_tuple` and `std::get<I>`;
  - structured bindings (`auto [a, b, c] = t;`);
  - `std::tie(a, b) = std::make_pair(1, 2);` or from a tuple, with up to three variables;
  - comparisons `==`, `!=`, `<`, `<=`, `>`, `>=`.
- `std::array<T, N>` (`<array>`): an aggregate around a built-in array with `size`, `empty`, `[]` (E0503 out of range), `at` (throws `std::out_of_range`), `front`, `back`, `begin`/`end` and `fill`, copied by value. Brace elision initializes it: `std::array<int, 3> a = {1, 2, 3};`.
- Non-type template parameters: `template <int N>`, `template <class T, int N>`, with arguments such as `<int, 3>`, `<K>` (a constant) or `<N + 1>`. Inside the template `N` is a constant, also usable as an array bound. It is deduced from arguments such as `Buf<int, N>`, and `Buf<int, 3>` and `Buf<int, 4>` are distinct types. They gave E0303 `unsupported-syntax`.
- Lambdas capture `this`:
  - `[this]`, and `[=]` or `[&]` in a member function, reach `this` and the object's members and member functions;
  - `[*this]` (C++17, feature `lambda-copies-this`) holds a copy of the object;
  - a lambda that runs after its object was deleted gives E0505 `use-after-free`.
  - Capturing `this` gave E0303 `unsupported-syntax`.
- `consteval` functions (C++20, feature `consteval`). Every call outside another consteval function is evaluated at compile time and becomes a constant, usable as an array bound. A call whose value is not a constant gives E0216 `not-constant`.
- Three-way comparison and defaulted comparisons (C++20, feature `three-way-comparison`):
  - `a <=> b` on a class's `operator<=>`, and on numbers, which gives `std::strong_ordering` for integers and `std::partial_ordering` for floating point;
  - `<compare>` has `std::strong_ordering`, `std::weak_ordering` and `std::partial_ordering`, compared with `0`, each converting to the weaker ones;
  - `auto operator<=>(const P&) const = default;` compares member by member in their common category, and declares a defaulted `operator==` if the class has none;
  - `a < b`, `<=`, `>`, `>=` are rewritten to `(a <=> b) < 0`..., and `a != b` to `!(a == b)`, when the class has no such operator, so `std::sort` of such a class needs no comparator.
- Designated initializers (C++20, feature `designated-initializers`): `Order o = {.x = 5, .y = 2};`, `Order{.y = 2}`. Members without a designator are value-initialized or take their default member initializer.
- E0242 `designator-order` (`member`): a designator out of declaration order, repeated, or mixed with undesignated elements. A designator naming no member is E0218 `no-member`. Messages in cppi-run's English and Spanish catalogs.
- Direct-list-initialization `T{...}` (C++11): `Order{5, 2}`, `Point{1, 2}` (a constructor), `int{3}`, `int{}`, `std::vector<int>{1, 2}`, as a temporary, an argument or `auto p = Point{1, 2};`. It gave E0303 `unsupported-syntax`.
- E0241 `narrowing` (`from`, `to`): a conversion inside braces that may lose information, which C++11 forbids (`int{2.5}`, `int a[] = {2.5};`, `char c{300};`). A constant that fits is allowed. Messages in cppi-run's English and Spanish catalogs.
- Braced lists and `std::initializer_list<T>` (C++11, feature `initializer-lists`; E0301 below it):
  - `std::vector<int> v = {1, 2, 3};`, `v = {4, 5};` and `std::map<char, int> m = {{'a', 1}};`, through initializer-list constructors and `vector::operator=`; an initializer-list constructor wins, except that `{}` value-initializes;
  - a braced argument (`v.push_back({5, 2})`, `f({1, 2})`) is a temporary of the parameter's type;
  - `for (int x : {1, 2, 3})` iterates a `std::initializer_list` whose element type is deduced;
  - the elements live in a temporary array, destroyed at the end of the full-expression.
- Algorithms `std::count_if`, `std::find_if`, `std::find_if_not`, `std::all_of`, `std::any_of`, `std::none_of`, `std::min_element`/`std::max_element` with a comparator, `std::stable_sort` (with or without a comparator) and `std::iota` (`<numeric>`).
- Container adaptors `std::queue`, `std::stack` and `std::priority_queue<T, Container = std::vector<T>, Compare = std::less<T>>`, with `push`, `pop`, `front`/`back` or `top`, `empty` and `size`. `std::queue` is a ring buffer, so `pop` is O(1) and destroys the front at once. `std::priority_queue` is a binary heap with the largest element on top, or the smallest with `std::greater`. `front`, `back`, `top` and `pop` on an empty adaptor stop with E0503 `out-of-bounds`; real C++ leaves this undefined.
- Function objects `std::less<T>`, `std::greater<T>` and `std::equal_to<T>` (`<functional>`), which compare with `<`, `>` and `==`. For example, `std::sort(v.begin(), v.end(), std::greater<int>())` sorts in descending order.
- `std::pair` comparison operators: `==`, `!=`, `<`, `<=`, `>`, `>=`. They compare `first`, then `second`, with only the members' `==` and `<`. `std::sort` of pairs needs no comparator. A pair whose member type has no `<` reports E0239 `no-operator` for that type at the player's comparison, followed by the note E0240 `instantiated-from` (`function=std::operator< <P, int>`).

### Changed
- A library name newer than the standard in use is an error (E0304 `library-requires-standard`), as in real C++: `std::optional` at C++14, `std::make_unique` at C++11, `std::to_string` at C++98... Programs that 0.3.1 accepted may not compile now. The table covers the names of C++11 (`unique_ptr`, `shared_ptr`, `array`, `tuple`, `function`, `initializer_list`, `to_string`, `iota`, `all_of`...), C++14 (`make_unique`), C++17 (`optional`, `variant`, `visit`...), C++20 (the concepts, the orderings) and C++23, and members of library classes (`std::optional::and_then`).
- From C++11 on, a narrowing conversion inside braces is an error (E0241), as in real C++. `int a[] = {2.5};` compiled before; it still does at C++98.

### Fixed
- `template <size_t N>` and `template <int N>` no longer report E0301 "concepts require C++20": telling them from `template <Number T>` is left to analysis, which checks the concept's standard.
- `bool operator==(const P&) const = default;` compares the members. It was given an empty body, which ended without returning a value at run time (E0508).
- A cast to a class (`static_cast<T>(x)`) uses `x` itself, a conversion operator of `x` or a constructor of `T`. It gave E0211 `cannot-convert`.
- A range-for destroys the temporaries of its range when the loop ends. A returned `std::vector`, for example, was never destroyed, which leaked its storage (E0510) and skipped its elements' destructors.
- A data member that is a function object can be called: `comp_(a, b)` inside the class, and `obj.comp(a, b)` or `p->comp(a, b)` outside it. This gave E0200 `unknown-function` or E0204 `not-callable`.
- `std::vector` constructs and destroys only the elements it holds, as a real one does:
  - `reserve` constructs nothing;
  - `push_back` needs no default constructor;
  - `pop_back`, `clear`, `erase`, a shrinking `resize` and the vector's own end run the elements' destructors;
  - growing moves each element once (copies it without a move constructor), even when the pushed value is one of the elements.
  - `resize(n)` value-initializes the new elements, and `resize(n, value)` is new.
  - Operation counts do not change.
- A member function of a class template instance is defined only when it is used ([temp.inst]). `template <class A> struct W { bool operator<(const W&) const; ... }; W<P> a;` compiles although `P` has no `<`. Calling the member still reports the error, at the player's call when it is in the standard library. For example, `std::vector<N>::resize(3)` without `N()` gives E0232 at that line. Virtual functions are still defined with the class.
- A virtual call made while a base class's constructor or destructor runs calls that base's version, not the derived class's ([class.cdtor]). This holds for direct calls and for calls through a member function. `struct B { B() { std::cout << name(); } ... }; struct D : B { ... }; D d;` prints `B`, not `D`. The bookkeeping is not charged, so operation counts do not change. Classes with virtual bases keep the old behavior while they are being built or destroyed; once built, they dispatch as before.
- Operators written as function templates (`template <class A, class B> bool operator<(const Pr<A, B>&, const Pr<A, B>&)`) are found and deduced from the operands, also from the namespace of the operands' class. They gave E0239 `no-operator`.
- A function template may share its name with ordinary functions (`int f(int); template <class T> int f(T);`), declared before or after them. This gave E0208 `redefinition`. On equal conversions the ordinary function is chosen, and `f<int>(x)` calls the template.
- A missing operator used several times inside one standard library function is reported once at the player's call, not once per use.
- A function whose `return` value had an error no longer also gets the warning E0222 `missing-return`.
- Template operators are named `operator< <P, int>` in messages, not `operator<<P, int>`.

## [0.3.1] - 2026-10-09

### Added
- E0407 `internal-error` (`what`): a bug in cppi itself, not in the program. The VM reports it, with status `RuntimeError`, instead of popping an empty operand stack (`what=operand stack underflow`), which was undefined behavior in the host. Messages in cppi-run's English and Spanish catalogs.

### Fixed
- `std::visit` on a variant holding its first alternative crashed the VM, whatever the visitor did. A function with a deduced return type (`auto f()`, or a lambda without `-> T`) whose first `return` returned a void call (`return say(n);`) was compiled as returning a value, so the return popped an empty operand stack; the prelude's `std::visit` returns `f(...)` for alternative 0 first. Later void returns, and functions declared `void`, were never affected.

## [0.3.0] - 2026-10-09

### Fixed
- A class that implements every pure virtual function of its base can be created, including with its own constructor, a default member initializer, or when passed by value (`struct D : B { int f() override { return 1; } }; D d;`), instead of failing with E0225 `abstract-class` for the base. Bases with constructors were never affected.

## [0.2.0] - 2026-10-09

### Added
- Language phases 2–5: variables, operators and control flow; functions, overloading, recursion, arrays, pointers, references, `new`/`delete`, `struct`, `enum`, `switch`, namespaces; classes with constructors, destructors, copies, operator overloading, conversion operators, single/multiple/virtual inheritance and virtual functions; class and function templates.
- Modern C++: `auto`, lambdas, range-for, `nullptr`, `enum class`, rvalue references and `std::move`, `= delete`/`= default`, `explicit`, structured bindings, `if constexpr`, binary literals and digit separators.
- Standard library prelude written in C++: `std::cout`, `std::string`, `std::vector`, `std::map`, `std::pair`, algorithms, `std::unique_ptr`, `std::shared_ptr`, `std::optional` (ADR 0008).
- Undefined behavior detection as 5xx diagnostics with status `RuntimeError` (ADR 0009); `cppi::is_undefined_behavior()`.
- E0239 `no-operator` (`op`, `type`): a class used with an operator it does not have, such as `std::sort` of `std::pair`s or of a struct without a comparator (it was E0203 `argument-type-mismatch` with `expected=string`, from the only `operator<` in sight, std::string's) or `a == b` on a struct (E0210). Inside the standard library it is reported at the player's call and followed by the note E0240 `instantiated-from` (`function`, e.g. `std::sort<pair<int, int>>`). Messages in cppi-run's English and Spanish catalogs.
- Diagnostics E0208–E0237, E0402 `stack-overflow`, E0403 `out-of-memory`, E0500–E0513.
- Debugger API in `Execution`: breakpoints, `step_line()`, `call_stack()`, `globals()`, `StackFrame`, `Variable`, `RunStatus::Paused`.
- The debugger shows `std::vector` by its elements (`{4, 7}`, with one child per element) and `std::string` by its text (`"hay"`) instead of their internal fields.
- A name used without its namespace suggests the qualified one: `greet()` → "did you mean 'english::greet'?", `cout` → `std::cout`.
- `CostModel::Unit::Statement` (opt-in; `Instruction` stays the default): each statement the player wrote costs `CostModel::statement` every time it runs, and so does each evaluation of the condition of an `if`, a loop or a `switch`, so "one line, one operation" and the budget does not depend on code generation (ADR 0011).
- Per-line operation profile: `RunResult::line_operations` and `Execution::line_operations()` (`LineOperations{line, operations}`), with library, implicit and host costs charged to the player's calling line.
- `ProgramCache`, `RunResult::output`/`Execution::output()`/`ExecutionObserver::on_output()`, `CostModel::library_instruction`, `RunOptions::max_call_depth`.
- Script mode accepts `int main()` and `#include`, and statements that tree-sitter rejects at the top level (ADR 0010).
- Examples and golden cases for exceptions, `std::cout`, undefined behavior and classes.
- Every integer type: `short`, `unsigned` and `signed` forms, with standard literal types and wrapping unsigned arithmetic.
- Delegating constructors (feature key `delegating-constructors`), static data members and static member functions, `inline` static members.
- `constexpr` functions evaluated at compile time (`ConstexprInterpreter`).
- Member function templates, default template arguments, generic lambdas, deduced `auto` return types; `if constexpr` discards the other branch.
- Exceptions: `throw`, `try`/`catch`, rethrow, unwinding with destructors, the standard exception classes; E0404–E0406. `vector::at`, `string::at` and `optional::value` throw.
- `std::variant` with `get`, `get_if`, `holds_alternative` and `visit`.
- C++20 concepts: `concept`, `requires` clauses and expressions, constrained parameters, abbreviated function templates, ordering by constraints, standard concepts; E0238 `constraints-not-satisfied`.
- Base classes named with a scope or as template instances (`struct E : std::exception`, `struct B : Box<int>`).

### Changed
- Code generation emits fewer instructions for the same program, so the same solution costs fewer operations with the default `CostModel` (and runs faster): conditions become jumps (`&&`, `||`, `!`, and a fused compare-and-jump `JUMP_CMP`), loops test at the bottom, `i++` on an `int`/`long` variable is one `INC`, `x += e` skips the address, constant expressions and `const` variables are folded, no-op conversions (`RETYPE`) are gone, and jumps are threaded. cppi-farm's shortest-path solution goes from 12,973 to 9,222 operations, the travelling salesman from 208,122 to 150,188, memoization from 6,911 to 6,012 (`bench/LevelBench.cpp`). Diagnostics and the lines the debugger steps through do not change. Levels calibrated with exact operation counts need new numbers.
- Unit tests use GoogleTest (`gtest/1.17.0`) instead of Catch2. Suites are named after their file (`Parser`, `Compile`...); threaded tests are in `*Threads` suites, labelled `threads` in ctest.
- **Breaking:** public headers renamed to PascalCase, one per class (`<cppi/cppi.hpp>` → `<cppi/Cppi.hpp>`, `<cppi/host.hpp>` → `<cppi/HostRegistry.hpp>`, ...). `HostRegistry::FunctionBuilder` is now `cppi::FunctionBuilder`.
- Internals split into one class per file: `CompilerPipeline`, `DiagnosticFactory`, `FeatureGate`, `ExpressionBinder`, `ImplicitConversions`, `NameSuggester`, `TreeConverter`, `SyntaxChecker`, `CodeGenerator`, `ConstantPool`, `Disassembler`, `OperationBudget`, `HostCallInvoker`.
- `cppi-run`: one `MessageCatalog` per language (`EnglishCatalog`, `SpanishCatalog`), `FarmHostBindings` separates the farm from the interpreter, `Application` and `CommandLineParser` replace the logic in `main`.

### Fixed
- A compound assignment to a `double` (`d /= 2`, `d += x`) converted the variable's value as if it were an integer before operating, so `double d = 5; d /= 2;` gave `4.88191e+18`; inside a `constexpr` function it made the call not a constant.
- CI: every job past Format was skipped while Format failed; once it ran, these surfaced and are fixed: GCC 13 Release false positives (`-Wstringop-overflow` in `DeclarationBinder`, `-Wnull-dereference` in a test), a 32-bit sign conversion in `Memory`, MSVC's C4996 on `getenv` in cppi-run, clang-tidy `readability-qualified-auto` in `Feature.cpp`, and the coverage report's missing output folder.
- WebAssembly: test executables get a 5 MB stack, as in Godot's web export (Emscripten's default is 64 KiB), and constexpr calls nest at most 256 deep instead of 512, which overflowed the ~1 MB machine stack of Node.js and browsers.
- Builds with Clang 14 (explicit deduction guide for `Overloaded`; no `std::ranges::reverse_view`, which Clang 14 cannot use with libstdc++ 11).
- Number formatting no longer depends on the C locale (`NumberFormat::shortest`).
- Floating-point literals are read with `std::from_chars` and doubles are printed with `std::to_chars` (`%g`, 6 significant digits, exactly as `std::cout`), without iostreams or the C++ locale. In cppi-farm, a Godot extension with a static libstdc++ next to the system's (loaded by the Vulkan driver) crashed with SIGSEGV in `basic_istream::_M_extract` on any literal such as `5.0`, because the two libraries' locale facets got mixed. Standard libraries without floating-point `<charconv>` (libc++ before 20) use an exact parser for common literals, `strtod` and `snprintf`, adjusted for the C locale's decimal point. `src/` no longer uses `<sstream>` or `<locale>`.
- `Guard g(n);` inside a function is an object, not a function declaration (the most vexing parse).
- `nullptr` and `NULL` with newer tree-sitter-cpp grammars (node kind `null`).
- `std::vector<bool> seen(kWidth * kHeight, false);` and similar direct initializations whose arguments all start with a name (a variable, an enumerator, `true`/`false`/`nullptr`, or expressions such as `a * b`, `a & b`, `a[i]`) are objects again instead of function declarations that failed with E0214 `unknown-type`. A prototype whose parameters can all be types (`int f(int, Direction);`, `T x(U);`) is still a function.
- `new T` and `new T[n]` for a struct without constructors now construct its members (a `std::string`, default member initializers): `std::vector` of an aggregate such as `struct R { std::string n; int s; };` failed with E0502 `uninitialized-read` on the first `push_back`, because `reserve` assigned to strings that were never constructed.
- A forgotten `;`, `)` or `}` is reported as E0101 `missing-token` right after the last token before it, also where tree-sitter only produced an ERROR (`int a =-5.0` ⏎ `std::cout << a;` was E0100 at 1:8) or put its MISSING node after the next token (`move(East)` ⏎ `}` was reported after the `}`). The parser tries inserting each token at the boundaries before the error and keeps the one that lets it parse further; up to three forgotten tokens are reported. E0101 gets an optional `line` argument when the token belongs at the end of that line, and cppi-run says "missing ';' at the end of line 1" (`missing-token-at-line-end` in its catalogs).
- No false E0222 `missing-return` warning for a function that ends in a `switch` with a `default` whose cases all return (with or without falling through), such as `Direction opposite(Direction d) { switch (d) { case North: return South; ... default: return East; } }`. A `break` after a `return` no longer counts as leaving a `switch` or an endless loop, and a `break` inside a `try` does.
- A function left without its closing `}` at the end of the program is a syntax error again: the script-mode reading closed it with the `}` it adds around the program.
- Runtime errors inside implicit copies, assignments and default constructors (and calls made from them, such as a stack overflow) are reported at the player's line that caused them, not at 0:0.
- `new T(other)` for classes without constructors.
- String literals are written into static storage before the program starts, with no instructions (stepping starts at the player's first line).
- CI: `clang-format` 18 is the reference version; the benchmark workflow creates the `gh-pages` history branch on the first run on `master`.

## [0.1.0] - 2026-10-01

### Added
- Full pipeline: parser (tree-sitter-cpp) → semantic analysis → bytecode → virtual machine.
- Language phase 1: host function calls with literals, enums, and nested calls; C++ implicit conversions.
- `HostRegistry` with a fluent builder for functions and enums.
- Feature locking by standard (C++98–C++26) and by level.
- Diagnostics with stable codes and suggestions.
- Operation budget, step-by-step execution, and observers.
- `cppi-run`: console with a simulated farm and messages in Spanish and English.
- Unit and golden tests, benchmarks, fuzzing, CI/CD for five platforms, and a Conan package.
