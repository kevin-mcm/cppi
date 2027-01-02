/// @file TypeTraits.cpp
/// @brief The part of the library about types: std::is_same, std::conditional, std::decay...
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <algorithm>
#include <array>

namespace cppi::library {

namespace {

/// Also with `_t` or `_v` at the end.
constexpr auto kNames = std::to_array<std::string_view>({
    "add_const",
    "add_lvalue_reference",
    "add_pointer",
    "add_rvalue_reference",
    "bool_constant",
    "common_type",
    "conditional",
    "conjunction",
    "constructible_from",
    "copy_constructible",
    "copyable",
    "decay",
    "default_initializable",
    "disjunction",
    "enable_if",
    "equality_comparable",
    "equality_comparable_with",
    "false_type",
    "integral_constant",
    "invocable",
    "invoke_result",
    "is_arithmetic",
    "is_array",
    "is_assignable",
    "is_base_of",
    "is_class",
    "is_const",
    "is_constructible",
    "is_convertible",
    "is_copy_assignable",
    "is_copy_constructible",
    "is_default_constructible",
    "is_enum",
    "is_floating_point",
    "is_function",
    "is_fundamental",
    "is_integral",
    "is_invocable",
    "is_invocable_r",
    "is_lvalue_reference",
    "is_move_assignable",
    "is_move_constructible",
    "is_null_pointer",
    "is_object",
    "is_pointer",
    "is_reference",
    "is_rvalue_reference",
    "is_same",
    "is_scalar",
    "is_signed",
    "is_unsigned",
    "is_void",
    "make_signed",
    "make_unsigned",
    "movable",
    "move_constructible",
    "negation",
    "predicate",
    "regular",
    "remove_const",
    "remove_cv",
    "remove_cvref",
    "remove_extent",
    "remove_pointer",
    "remove_reference",
    "semiregular",
    "swappable",
    "totally_ordered",
    "true_type",
    "type_identity",
    "void_t",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- A value and a type in a type ---------------------------------------------

    template <class T, T V>
    struct integral_constant {
        static constexpr T value = V;
        typedef T value_type;
        typedef integral_constant<T, V> type;
        constexpr operator T() const { return V; }
        constexpr T operator()() const { return V; }
    };
    template <bool B>
    using bool_constant = integral_constant<bool, B>;
    typedef integral_constant<bool, true> true_type;
    typedef integral_constant<bool, false> false_type;

    template <class T>
    struct type_identity {
        typedef T type;
    };

    // --- Choosing a type ------------------------------------------------------------

    template <bool C, class T, class F>
    struct conditional {
        typedef T type;
    };
    template <class T, class F>
    struct conditional<false, T, F> {
        typedef F type;
    };
    template <bool C, class T = void>
    struct enable_if {};
    template <class T>
    struct enable_if<true, T> {
        typedef T type;
    };
    template <class... Ts>
    using void_t = void;

    // --- Changing a type --------------------------------------------------------------

    template <class T>
    struct remove_reference {
        typedef T type;
    };
    template <class T>
    struct remove_reference<T&> {
        typedef T type;
    };
    template <class T>
    struct remove_reference<T&&> {
        typedef T type;
    };
    template <class T>
    struct remove_const {
        typedef T type;
    };
    template <class T>
    struct remove_const<const T> {
        typedef T type;
    };
    template <class T>
    struct remove_cv {
        typedef typename remove_const<T>::type type;
    };
    template <class T>
    struct remove_cvref {
        typedef typename remove_const<typename remove_reference<T>::type>::type type;
    };
    template <class T>
    struct remove_pointer {
        typedef T type;
    };
    template <class T>
    struct remove_pointer<T*> {
        typedef T type;
    };
    template <class T>
    struct remove_extent {
        typedef T type;
    };
    template <class T, int N>
    struct remove_extent<T[N]> {
        typedef T type;
    };
    template <class T>
    struct add_const {
        typedef const T type;
    };
    template <class T>
    struct add_pointer {
        typedef typename remove_reference<T>::type* type;
    };
    template <class T>
    struct add_lvalue_reference {
        typedef T& type;
    };
    template <>
    struct add_lvalue_reference<void> {
        typedef void type;
    };
    template <class T>
    struct add_rvalue_reference {
        typedef T&& type;
    };
    template <>
    struct add_rvalue_reference<void> {
        typedef void type;
    };

    // --- Asking about a type -------------------------------------------------------

    template <class T, class U>
    struct is_same : bool_constant<__cppi_is_same<T, U>()> {};
    template <class T>
    struct is_const : bool_constant<__cppi_is_const<T>()> {};
    template <class T>
    struct is_void : bool_constant<__cppi_is_same<typename remove_const<T>::type, void>()> {};
    template <class T>
    struct is_null_pointer : bool_constant<__cppi_is_same<typename remove_const<T>::type, nullptr_t>()> {};
    template <class T>
    struct is_integral : bool_constant<__cppi_is_integral<T>()> {};
    template <class T>
    struct is_floating_point : bool_constant<__cppi_is_floating_point<T>()> {};
    template <class T>
    struct is_arithmetic : bool_constant<__cppi_is_arithmetic<T>()> {};
    template <class T>
    struct is_signed : bool_constant<__cppi_is_signed<T>()> {};
    template <class T>
    struct is_unsigned : bool_constant<__cppi_is_unsigned<T>()> {};
    template <class T>
    struct is_class : bool_constant<__cppi_is_class<T>()> {};
    template <class T>
    struct is_enum : bool_constant<__cppi_is_enum<T>()> {};
    template <class T>
    struct is_pointer : bool_constant<__cppi_is_pointer<T>()> {};
    template <class T>
    struct is_fundamental : bool_constant<is_arithmetic<T>::value || is_void<T>::value || is_null_pointer<T>::value> {};
    template <class T>
    struct is_scalar
        : bool_constant<is_arithmetic<T>::value || is_enum<T>::value || is_pointer<T>::value ||
                        is_null_pointer<T>::value> {};
    template <class T>
    struct is_array : false_type {};
    template <class T, int N>
    struct is_array<T[N]> : true_type {};
    template <class T>
    struct is_lvalue_reference : false_type {};
    template <class T>
    struct is_lvalue_reference<T&> : true_type {};
    template <class T>
    struct is_rvalue_reference : false_type {};
    template <class T>
    struct is_rvalue_reference<T&&> : true_type {};
    template <class T>
    struct is_reference : bool_constant<is_lvalue_reference<T>::value || is_rvalue_reference<T>::value> {};
    template <class T>
    struct is_function : false_type {};
    template <class R, class... Args>
    struct is_function<R(Args...)> : true_type {};
    template <class T>
    struct is_object
        : bool_constant<!is_reference<T>::value && !is_void<T>::value && !is_function<T>::value> {};
    template <class Base, class Derived>
    struct is_base_of : bool_constant<__cppi_is_base_of<Base, Derived>()> {};
    template <class From, class To>
    struct is_convertible : bool_constant<__cppi_is_convertible<From, To>()> {};

    template <class T, class... Args>
    struct is_constructible : bool_constant<requires { T(declval<Args>()...); }> {};
    template <class T>
    struct is_default_constructible : bool_constant<requires { T(); }> {};
    template <class T>
    struct is_copy_constructible : bool_constant<requires(const T& other) { T(other); }> {};
    template <class T>
    struct is_move_constructible : bool_constant<requires { T(declval<T>()); }> {};
    template <class T, class U>
    struct is_assignable : bool_constant<requires { declval<T>() = declval<U>(); }> {};
    template <class T>
    struct is_copy_assignable : bool_constant<requires(T& object, const T& other) { object = other; }> {};
    template <class T>
    struct is_move_assignable : bool_constant<requires(T& object) { object = declval<T>(); }> {};
    template <class F, class... Args>
    struct is_invocable : bool_constant<requires { __cppi_invoke(declval<F>(), declval<Args>()...); }> {};
    template <class F, class... Args>
    struct invoke_result {
        typedef decltype(__cppi_invoke(declval<F>(), declval<Args>()...)) type;
    };
    template <class R, class F, class... Args>
    struct is_invocable_r : false_type {};
    template <class R, class F, class... Args>
        requires is_invocable<F, Args...>::value
    struct is_invocable_r<R, F, Args...>
        : bool_constant<is_void<R>::value || is_convertible<typename invoke_result<F, Args...>::type, R>::value> {};

    // --- Combining answers -----------------------------------------------------------

    template <class... Ts>
    struct conjunction : bool_constant<(Ts::value && ...)> {};
    template <class... Ts>
    struct disjunction : bool_constant<(Ts::value || ...)> {};
    template <class T>
    struct negation : bool_constant<!T::value> {};

    template <class T>
    struct decay {
        typedef typename remove_const<typename remove_reference<T>::type>::type __plain;
        typedef typename conditional<is_array<__plain>::value, typename remove_extent<__plain>::type*,
                                     __plain>::type type;
    };
    template <class... Ts>
    struct common_type;
    template <class T>
    struct common_type<T> {
        typedef typename decay<T>::type type;
    };
    template <class A, class B, class... Rest>
    struct common_type<A, B, Rest...> {
        typedef typename common_type<decltype(true ? declval<A>() : declval<B>()), Rest...>::type type;
    };
    template <class T>
    struct make_unsigned;
    template <>
    struct make_unsigned<char> {
        typedef unsigned char type;
    };
    template <>
    struct make_unsigned<unsigned char> {
        typedef unsigned char type;
    };
    template <>
    struct make_unsigned<short> {
        typedef unsigned short type;
    };
    template <>
    struct make_unsigned<unsigned short> {
        typedef unsigned short type;
    };
    template <>
    struct make_unsigned<int> {
        typedef unsigned int type;
    };
    template <>
    struct make_unsigned<unsigned int> {
        typedef unsigned int type;
    };
    template <>
    struct make_unsigned<long> {
        typedef unsigned long type;
    };
    template <>
    struct make_unsigned<unsigned long> {
        typedef unsigned long type;
    };
    template <class T>
    struct make_signed;
    template <>
    struct make_signed<char> {
        typedef signed char type;
    };
    template <>
    struct make_signed<unsigned char> {
        typedef signed char type;
    };
    template <>
    struct make_signed<short> {
        typedef short type;
    };
    template <>
    struct make_signed<unsigned short> {
        typedef short type;
    };
    template <>
    struct make_signed<int> {
        typedef int type;
    };
    template <>
    struct make_signed<unsigned int> {
        typedef int type;
    };
    template <>
    struct make_signed<long> {
        typedef long type;
    };
    template <>
    struct make_signed<unsigned long> {
        typedef long type;
    };

    // --- The short forms (C++14) ----------------------------------------------------

    template <class T>
    using type_identity_t = typename type_identity<T>::type;
    template <bool C, class T, class F>
    using conditional_t = typename conditional<C, T, F>::type;
    template <bool C, class T = void>
    using enable_if_t = typename enable_if<C, T>::type;
    template <class T>
    using remove_reference_t = typename remove_reference<T>::type;
    template <class T>
    using remove_const_t = typename remove_const<T>::type;
    template <class T>
    using remove_cv_t = typename remove_cv<T>::type;
    template <class T>
    using remove_cvref_t = typename remove_cvref<T>::type;
    template <class T>
    using remove_pointer_t = typename remove_pointer<T>::type;
    template <class T>
    using remove_extent_t = typename remove_extent<T>::type;
    template <class T>
    using add_const_t = typename add_const<T>::type;
    template <class T>
    using add_pointer_t = typename add_pointer<T>::type;
    template <class T>
    using add_lvalue_reference_t = typename add_lvalue_reference<T>::type;
    template <class T>
    using add_rvalue_reference_t = typename add_rvalue_reference<T>::type;
    template <class T>
    using decay_t = typename decay<T>::type;
    template <class... Ts>
    using common_type_t = typename common_type<Ts...>::type;
    template <class T>
    using make_signed_t = typename make_signed<T>::type;
    template <class T>
    using make_unsigned_t = typename make_unsigned<T>::type;
    template <class F, class... Args>
    using invoke_result_t = typename invoke_result<F, Args...>::type;

    // --- The short forms (C++17) ----------------------------------------------------

    template <class T, class U>
    constexpr bool is_same_v = is_same<T, U>::value;
    template <class T>
    constexpr bool is_const_v = is_const<T>::value;
    template <class T>
    constexpr bool is_void_v = is_void<T>::value;
    template <class T>
    constexpr bool is_null_pointer_v = is_null_pointer<T>::value;
    template <class T>
    constexpr bool is_integral_v = is_integral<T>::value;
    template <class T>
    constexpr bool is_floating_point_v = is_floating_point<T>::value;
    template <class T>
    constexpr bool is_arithmetic_v = is_arithmetic<T>::value;
    template <class T>
    constexpr bool is_signed_v = is_signed<T>::value;
    template <class T>
    constexpr bool is_unsigned_v = is_unsigned<T>::value;
    template <class T>
    constexpr bool is_class_v = is_class<T>::value;
    template <class T>
    constexpr bool is_enum_v = is_enum<T>::value;
    template <class T>
    constexpr bool is_pointer_v = is_pointer<T>::value;
    template <class T>
    constexpr bool is_fundamental_v = is_fundamental<T>::value;
    template <class T>
    constexpr bool is_scalar_v = is_scalar<T>::value;
    template <class T>
    constexpr bool is_array_v = is_array<T>::value;
    template <class T>
    constexpr bool is_lvalue_reference_v = is_lvalue_reference<T>::value;
    template <class T>
    constexpr bool is_rvalue_reference_v = is_rvalue_reference<T>::value;
    template <class T>
    constexpr bool is_reference_v = is_reference<T>::value;
    template <class T>
    constexpr bool is_function_v = is_function<T>::value;
    template <class T>
    constexpr bool is_object_v = is_object<T>::value;
    template <class Base, class Derived>
    constexpr bool is_base_of_v = is_base_of<Base, Derived>::value;
    template <class From, class To>
    constexpr bool is_convertible_v = is_convertible<From, To>::value;
    template <class T, class... Args>
    constexpr bool is_constructible_v = is_constructible<T, Args...>::value;
    template <class T>
    constexpr bool is_default_constructible_v = is_default_constructible<T>::value;
    template <class T>
    constexpr bool is_copy_constructible_v = is_copy_constructible<T>::value;
    template <class T>
    constexpr bool is_move_constructible_v = is_move_constructible<T>::value;
    template <class T, class U>
    constexpr bool is_assignable_v = is_assignable<T, U>::value;
    template <class T>
    constexpr bool is_copy_assignable_v = is_copy_assignable<T>::value;
    template <class T>
    constexpr bool is_move_assignable_v = is_move_assignable<T>::value;
    template <class F, class... Args>
    constexpr bool is_invocable_v = is_invocable<F, Args...>::value;
    template <class R, class F, class... Args>
    constexpr bool is_invocable_r_v = is_invocable_r<R, F, Args...>::value;
    template <class... Ts>
    constexpr bool conjunction_v = conjunction<Ts...>::value;
    template <class... Ts>
    constexpr bool disjunction_v = disjunction<Ts...>::value;
    template <class T>
    constexpr bool negation_v = negation<T>::value;

    // --- More concepts (C++20) ------------------------------------------------------

    template <class T, class... Args>
    concept constructible_from = is_constructible<T, Args...>::value;
    template <class T>
    concept default_initializable = is_default_constructible<T>::value;
    template <class T>
    concept move_constructible = is_move_constructible<T>::value;
    template <class T>
    concept copy_constructible = move_constructible<T> && is_copy_constructible<T>::value;
    template <class T>
    concept swappable = requires(T& a, T& b) { swap(a, b); };
    template <class T>
    concept movable = move_constructible<T> && is_move_assignable<T>::value;
    template <class T>
    concept copyable = copy_constructible<T> && movable<T> && is_copy_assignable<T>::value;
    template <class T>
    concept semiregular = copyable<T> && default_initializable<T>;
    template <class T, class U>
    concept equality_comparable_with = requires(const T& a, const U& b) {
        { a == b } -> convertible_to<bool>;
        { a != b } -> convertible_to<bool>;
    };
    template <class T>
    concept equality_comparable = equality_comparable_with<T, T>;
    template <class T>
    concept totally_ordered = equality_comparable<T> && requires(const T& a, const T& b) {
        { a < b } -> convertible_to<bool>;
        { a > b } -> convertible_to<bool>;
        { a <= b } -> convertible_to<bool>;
        { a >= b } -> convertible_to<bool>;
    };
    template <class T>
    concept regular = semiregular<T> && equality_comparable<T>;
    template <class F, class... Args>
    concept invocable = is_invocable<F, Args...>::value;
    template <class F, class... Args>
    concept predicate = invocable<F, Args...> && requires(F f, Args... args) {
        { __cppi_invoke(f, args...) } -> convertible_to<bool>;
    };
}
)cppi";

/// The names that end in `_t` or `_v`: is_same_v, remove_const_t.
bool names(std::string_view word) noexcept {
    return (word.ends_with("_t") || word.ends_with("_v")) &&
           std::ranges::binary_search(kNames, word.substr(0, word.size() - 2));
}

}  // namespace

LibraryPart LibraryParts::types() noexcept {
    return {LibraryPart::Topic::Types, kSource, kNames, names, {}};
}

}  // namespace cppi::library
