#pragma once

/// @file Feature.hpp
/// @brief The individual language features a game can lock or unlock.
///
/// A construct is accepted only if (1) the selected standard already includes
/// it and (2) the game has not locked it.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include <cppi/Standard.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace cppi {

/// Individual language features. The enumerator order is part of the ABI of
/// saved games, so new features are only ever appended before `Count`.
enum class Feature : std::uint8_t {
    // --- C++98 -----------------------------------------------------------
    /// Calling functions, e.g. `harvest();`.
    FunctionCalls,
    /// Declaring and assigning variables.
    Variables,
    /// Arithmetic, comparison and logical operators.
    Operators,
    /// `if`, `else` and `switch`.
    Conditionals,
    /// `while`, `do`/`while` and `for`.
    Loops,
    /// Compound statements `{ ... }`.
    Blocks,
    /// Functions the player defines.
    UserFunctions,
    /// Built-in arrays.
    Arrays,
    /// String literals and std::string.
    Strings,
    /// `float` and `double`.
    FloatingPoint,
    /// `struct` types.
    Structs,
    /// `class` types: access control, constructors, member functions.
    Classes,
    /// Base classes and virtual functions.
    Inheritance,
    /// Unscoped enumerations.
    Enums,
    /// Pointers, `new` and `delete`.
    Pointers,
    /// References.
    References,
    /// Function and class templates.
    Templates,
    /// Namespaces and `using`.
    Namespaces,
    /// `throw`, `try` and `catch`.
    Exceptions,
    /// Preprocessor directives.
    Preprocessor,
    // --- C++11 -----------------------------------------------------------
    /// `auto` type deduction.
    Auto,
    /// Range-based `for`.
    RangeFor,
    /// Lambda expressions.
    Lambdas,
    /// The `nullptr` literal.
    Nullptr,
    /// Scoped enumerations (`enum class`).
    EnumClass,
    /// `static_assert`.
    StaticAssert,
    /// `constexpr` variables and functions.
    Constexpr,
    /// `using Name = Type;`.
    TypeAliases,
    // --- C++14 -----------------------------------------------------------
    /// Binary integer literals: `0b1010`.
    BinaryLiterals,
    /// Digit separators: `1'000'000`.
    DigitSeparators,
    // --- C++17 -----------------------------------------------------------
    /// `auto [x, y] = ...;`.
    StructuredBindings,
    /// `if constexpr`.
    IfConstexpr,
    // --- C++20 -----------------------------------------------------------
    /// Concepts and `requires` clauses.
    Concepts,
    /// Coroutines (`co_await`, `co_yield`, `co_return`).
    Coroutines,
    /// Modules (`import`, `export`).
    Modules,

    // --- Appended later (grouped by standard in the table, not here) ------
    DelegatingConstructors,     ///< C++11: `A() : A(0) {}`
    InitializerLists,           ///< C++11: `std::vector<int> v = {1, 2};`, `f({1, 2})`, `v = {3, 4}`
    DesignatedInitializers,     ///< C++20: `Order o = {.x = 5, .y = 2};`
    ThreeWayComparison,         ///< C++20: `a <=> b`, defaulted `operator<=>` and `operator==`
    Consteval,                  ///< C++20: `consteval int sq(int x)`, evaluated at compile time
    LambdaCopiesThis,           ///< C++17: `[*this]`, a lambda holding a copy of the object
    MultidimensionalSubscript,  ///< C++23: `m[2, 3]`, an `operator[]` with any number of parameters
    VariadicMacros,             ///< C++11: `#define LOG(...)` and `__VA_ARGS__`
    VaOpt,                      ///< C++20: `__VA_OPT__`
    Elifdef,                    ///< C++23: `#elifdef` and `#elifndef`
    UserDefinedLiterals,        ///< C++11: `100ms`, `"text"s` and the `operator""_km` of a program
    ClassTemplateDeduction,     ///< C++17: `std::pair p(1, 2.5);`, a class template without its `<...>`
    Friends,                    ///< C++98: `friend class Barn;`, `friend int peek(const Cow& c);`
    StaticLocals,               ///< C++98: `static int calls = 0;` in a function
    TemplateSpecialization,     ///< C++98: `template <> struct Name<int> { ... };`
    DynamicCast,                ///< C++98: `dynamic_cast<Cow*>(animal)`
    Unions,                     ///< C++98: `union Value { int i; double d; };`
    VariadicTemplates,          ///< C++11: `template <class... Args>` and `sizeof...(Args)`
    Decltype,                   ///< C++11: `decltype(x + y) z;`
    TrailingReturnTypes,        ///< C++11: `auto add(int a, int b) -> int`
    RawStrings,                 ///< C++11: `R"(C:\new)"`
    InheritedConstructors,      ///< C++11: `using Animal::Animal;`
    Attributes,                 ///< C++11: `[[nodiscard]] int count();`
    VariableTemplates,          ///< C++14: `template <class T> constexpr T pi = T(3.14);`
    IfInitializers,             ///< C++17: `if (int n = count(); n > 0)`, also in a `switch`
    FoldExpressions,            ///< C++17: `(args + ...)`
    NestedNamespaces,           ///< C++17: `namespace farm::barn { ... }`
    UsingEnum,                  ///< C++20: `using enum Color;`
    TemplateLambdas,            ///< C++20: `[]<class T>(T x) { ... }`
    Constinit,                  ///< C++20: `constinit int cows = 4;`
    IfConsteval,                ///< C++23: `if consteval { ... }`
    ExplicitObject,             ///< C++23: `int get(this const Box& self)`

    Count  // must stay last
};

/// Number of features (the enumerators before Feature::Count).
inline constexpr std::size_t kFeatureCount = static_cast<std::size_t>(Feature::Count);

/// The first standard that contains the feature.
/// @param feature The feature to look up.
[[nodiscard]] Standard introduced_in(Feature feature) noexcept;

/// Stable identifier ("loops", "lambdas", ...), meant to be used as a key in
/// translation catalogs and save files.
/// @param feature The feature to look up.
[[nodiscard]] std::string_view feature_key(Feature feature) noexcept;

/// Inverse of feature_key(). Returns nullopt if unknown.
/// @param key A key returned by feature_key().
[[nodiscard]] std::optional<Feature> parse_feature(std::string_view key) noexcept;

}  // namespace cppi
