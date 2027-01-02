#pragma once

/// @file DiagCode.hpp
/// @brief Stable diagnostic codes.
///
/// They are a public contract: never renumbered or reused (see
/// docs/diagnostics.md).
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include <cstdint>
#include <string>
#include <string_view>

namespace cppi {

/// Diagnostic codes. Numeric values are stable and grouped by phase:
///   1xx syntax, 2xx semantic, 3xx language features, 4xx runtime,
///   5xx undefined behavior caught at runtime.
enum class DiagCode : std::uint16_t {
    // Syntax ------------------------------------------------------------
    SyntaxError = 100,     ///< args: none
    MissingToken = 101,    ///< args: token
    NestingTooDeep = 102,  ///< args: limit
    // The preprocessor ---------------------------------------------------
    UnknownDirective = 103,         ///< args: name, [suggestion]
    InvalidDirective = 104,         ///< args: directive ("define")
    UnterminatedConditional = 105,  ///< args: directive (an `#if` without its `#endif`)
    UnmatchedDirective = 106,       ///< args: directive (an `#endif` without its `#if`)
    UnclosedMacroCall = 107,        ///< args: macro
    DirectiveMessage = 108,         ///< error or warning; args: [message] (`#error`, `#warning`)
    InvalidPaste = 109,             ///< args: left, right (two pieces that `##` cannot join)
    ExpansionTooLarge = 110,        ///< args: limit (pieces of code that macros can write)
    ExpandedFrom = 111,             ///< note; args: macro, text (what the macro above became)
    UnknownEscape = 112,            ///< warning; args: escape (`"\_"`: it has no meaning)
    // Semantic ----------------------------------------------------------
    UnknownFunction = 200,          ///< args: name, [suggestion]
    UnknownIdentifier = 201,        ///< args: name, [suggestion]
    ArgumentCountMismatch = 202,    ///< args: function, expected, actual
    ArgumentTypeMismatch = 203,     ///< args: function, index (1-based), expected, actual
    NotCallable = 204,              ///< args: name
    IntegerOutOfRange = 205,        ///< args: literal
    FunctionNotCalled = 206,        ///< args: name (a function used without `()`)
    ExpressionHasNoEffect = 207,    ///< warning; args: none
    Redefinition = 208,             ///< args: name
    NotAssignable = 209,            ///< args: [name]
    InvalidOperands = 210,          ///< args: op, left, [right]
    CannotConvert = 211,            ///< args: from, to
    MisplacedJump = 212,            ///< args: statement ("break", "continue")
    ReturnTypeMismatch = 213,       ///< args: function, expected, actual
    UnknownType = 214,              ///< args: name, [suggestion]
    InvalidArraySize = 215,         ///< args: [size]
    NotConstant = 216,              ///< args: none
    DuplicateCase = 217,            ///< args: value
    NoMember = 218,                 ///< args: type, member, [suggestion]
    NotSubscriptable = 219,         ///< args: type
    TooManyInitializers = 220,      ///< args: expected, actual
    UninitializedConst = 221,       ///< args: name
    MissingReturn = 222,            ///< warning; args: function
    InaccessibleMember = 223,       ///< args: member, class, access
    AmbiguousName = 224,            ///< args: name
    AbstractClass = 225,            ///< args: class, [function]
    NoMatchingFunction = 226,       ///< args: function, arguments
    StaticAssertionFailed = 227,    ///< args: [message]
    AssignmentInCondition = 228,    ///< warning; args: none
    ReferenceNeedsLvalue = 229,     ///< args: type
    UnsupportedType = 230,          ///< args: name
    DeclarationNotAllowed = 231,    ///< args: construct
    NoDefaultConstructor = 232,     ///< args: class
    NothingToOverride = 233,        ///< args: function
    TemplateDeduction = 234,        ///< args: function
    AmbiguousCall = 235,            ///< args: function, arguments
    UndefinedFunction = 236,        ///< args: function (declared, called, never defined)
    DeletedFunction = 237,          ///< args: function, [member] (that cannot be copied)
    ConstraintsNotSatisfied = 238,  ///< args: function, [constraint] (C++20 concepts)
    NoOperator = 239,               ///< args: op, type (a class without that operator)
    InstantiatedFrom = 240,         ///< note; args: function (the library code the error above is in)
    Narrowing = 241,                ///< args: from, to (a narrowing conversion inside braces, C++11)
    DesignatorOrder = 242,          ///< args: member (out of declaration order, repeated, or mixed)
    TemplateTooDeep = 243,          ///< args: template (it needs too many instances of itself)
    UnusedResult = 244,             ///< warning; args: function (`[[nodiscard]]`, C++17)
    DeprecatedFunction = 245,       ///< warning; args: function, [reason] (`[[deprecated]]`, C++14)
    NotPolymorphic = 246,           ///< args: class (`dynamic_cast` from a class without `virtual`)
    PackNotExpanded = 247,          ///< args: name (a pack without `...` after what uses it, C++11)
    NothingToExpand = 248,          ///< no args (`...` after something that names no pack)
    PackSizesDiffer = 249,          ///< args: first, second (packs expanded together)
    EmptyFold = 250,                ///< args: op (a fold of no elements without a first value, C++17)
    // Language features -------------------------------------------------
    FeatureLocked = 300,            ///< args: feature
    FeatureRequiresStandard = 301,  ///< args: feature, required, current
    FeatureNotImplemented = 302,    ///< args: feature
    UnsupportedSyntax = 303,        ///< args: construct
    LibraryRequiresStandard = 304,  ///< args: name (`std::optional`), standard (that introduced it)
    // Runtime -----------------------------------------------------------
    BudgetExhausted = 400,        ///< args: budget
    HostError = 401,              ///< args: function, error (host-defined code), detail
    StackOverflow = 402,          ///< args: depth
    OutOfMemory = 403,            ///< args: cells
    UncaughtException = 404,      ///< args: type, [what] (std::exception's message)
    ExceptionDuringUnwind = 405,  ///< args: type (thrown while another exception was unwinding)
    NoActiveException = 406,      ///< args: none (`throw;` outside a handler)
    InternalError = 407,          ///< args: what (a bug in cppi, not in the program)
    AssertionFailed = 408,        ///< args: condition (of an `assert`)
    Deadlock = 409,               ///< args: none (a WaitingThread note follows for each thread)
    WaitingThread = 410,          ///< note; args: thread, [name, owner], [target], [condition] (what it waits for)
    ThreadNotJoined = 411,        ///< args: none (a std::thread destroyed without join() or detach())
    // Undefined behavior ----------------------------------------------------
    DivisionByZero = 500,     ///< args: none
    IntegerOverflow = 501,    ///< args: type
    UninitializedRead = 502,  ///< args: [name]
    OutOfBounds = 503,        ///< args: index, size
    NullDereference = 504,    ///< args: none
    UseAfterFree = 505,       ///< args: none
    DoubleFree = 506,         ///< args: none
    InvalidDelete = 507,      ///< args: none
    FlowOffEnd = 508,         ///< args: function
    InvalidShift = 509,       ///< args: amount
    MemoryLeak = 510,         ///< warning; args: count
    PureVirtualCall = 511,    ///< args: function
    InvalidPointer = 512,     ///< args: none
    BadAccess = 513,          ///< args: what ("std::optional" or "std::expected")
    DataRace = 514,           ///< args: [name], thread, other (two threads that use it at once)
    RacingAccess = 515,       ///< note; args: thread (the other use of a DataRace)
    MutexNotOwned = 516,      ///< args: none (unlocked by a thread that does not hold it)
};

/// True for codes in the 5xx group.
/// @param code The diagnostic code to classify.
[[nodiscard]] constexpr bool is_undefined_behavior(DiagCode code) noexcept {
    return static_cast<unsigned>(code) >= 500 && static_cast<unsigned>(code) < 600;
}

/// Stable string key for a code, e.g. "unknown-function". Use it as the key
/// in translation catalogs.
/// @param code The diagnostic code.
/// @return Its kebab-case key.
[[nodiscard]] std::string_view diag_key(DiagCode code) noexcept;

/// "E0200"-style identifier, handy in error output and documentation.
/// @param code The diagnostic code.
/// @return Its identifier, "E" followed by four digits.
[[nodiscard]] std::string diag_id(DiagCode code);

}  // namespace cppi
