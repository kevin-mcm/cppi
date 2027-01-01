/// @file LibraryStandards.cpp
/// @brief Implementation of LibraryStandards.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-11-22

#include "library/LibraryStandards.hpp"

#include <algorithm>
#include <map>
#include <utility>

namespace cppi::library {

namespace {

struct Entry {
    std::string_view name;
    Standard since;
};

constexpr Entry kTable[] = {
    // C++11
    {"unique_ptr", Standard::Cpp11},
    {"shared_ptr", Standard::Cpp11},
    {"make_shared", Standard::Cpp11},
    {"to_string", Standard::Cpp11},
    {"array", Standard::Cpp11},
    {"tuple", Standard::Cpp11},
    {"make_tuple", Standard::Cpp11},
    {"tie", Standard::Cpp11},
    {"function", Standard::Cpp11},
    {"bad_function_call", Standard::Cpp11},
    {"initializer_list", Standard::Cpp11},
    {"iota", Standard::Cpp11},
    {"all_of", Standard::Cpp11},
    {"any_of", Standard::Cpp11},
    {"none_of", Standard::Cpp11},
    {"find_if_not", Standard::Cpp11},
    {"vector::emplace_back", Standard::Cpp11},
    {"queue::emplace", Standard::Cpp11},
    {"stack::emplace", Standard::Cpp11},
    {"priority_queue::emplace", Standard::Cpp11},
    {"system_error", Standard::Cpp11},
    {"errc", Standard::Cpp11},
    {"error_code", Standard::Cpp11},
    {"make_error_code", Standard::Cpp11},
    {"ref", Standard::Cpp11},
    {"cref", Standard::Cpp11},
    {"reference_wrapper", Standard::Cpp11},
    {"ratio", Standard::Cpp11},
    {"nano", Standard::Cpp11},
    {"micro", Standard::Cpp11},
    {"milli", Standard::Cpp11},
    {"centi", Standard::Cpp11},
    {"deci", Standard::Cpp11},
    {"kilo", Standard::Cpp11},
    {"mega", Standard::Cpp11},
    {"giga", Standard::Cpp11},
    {"chrono", Standard::Cpp11},
    {"atomic", Standard::Cpp11},
    {"atomic_bool", Standard::Cpp11},
    {"atomic_char", Standard::Cpp11},
    {"atomic_short", Standard::Cpp11},
    {"atomic_int", Standard::Cpp11},
    {"atomic_uint", Standard::Cpp11},
    {"atomic_long", Standard::Cpp11},
    {"atomic_ulong", Standard::Cpp11},
    {"atomic_llong", Standard::Cpp11},
    {"atomic_size_t", Standard::Cpp11},
    {"atomic_flag", Standard::Cpp11},
    {"memory_order", Standard::Cpp11},
    {"memory_order_relaxed", Standard::Cpp11},
    {"memory_order_consume", Standard::Cpp11},
    {"memory_order_acquire", Standard::Cpp11},
    {"memory_order_release", Standard::Cpp11},
    {"memory_order_acq_rel", Standard::Cpp11},
    {"memory_order_seq_cst", Standard::Cpp11},
    {"thread", Standard::Cpp11},
    {"this_thread", Standard::Cpp11},
    {"mutex", Standard::Cpp11},
    {"recursive_mutex", Standard::Cpp11},
    {"timed_mutex", Standard::Cpp11},
    {"recursive_timed_mutex", Standard::Cpp11},
    {"lock", Standard::Cpp11},
    {"try_lock", Standard::Cpp11},
    {"lock_guard", Standard::Cpp11},
    {"unique_lock", Standard::Cpp11},
    {"defer_lock", Standard::Cpp11},
    {"defer_lock_t", Standard::Cpp11},
    {"try_to_lock", Standard::Cpp11},
    {"try_to_lock_t", Standard::Cpp11},
    {"adopt_lock", Standard::Cpp11},
    {"adopt_lock_t", Standard::Cpp11},
    {"once_flag", Standard::Cpp11},
    {"call_once", Standard::Cpp11},
    {"cv_status", Standard::Cpp11},
    {"condition_variable", Standard::Cpp11},
    {"condition_variable_any", Standard::Cpp11},
    {"integral_constant", Standard::Cpp11},
    {"true_type", Standard::Cpp11},
    {"false_type", Standard::Cpp11},
    {"conditional", Standard::Cpp11},
    {"enable_if", Standard::Cpp11},
    {"remove_reference", Standard::Cpp11},
    {"remove_const", Standard::Cpp11},
    {"remove_cv", Standard::Cpp11},
    {"remove_pointer", Standard::Cpp11},
    {"remove_extent", Standard::Cpp11},
    {"add_const", Standard::Cpp11},
    {"add_pointer", Standard::Cpp11},
    {"add_lvalue_reference", Standard::Cpp11},
    {"add_rvalue_reference", Standard::Cpp11},
    {"is_same", Standard::Cpp11},
    {"is_const", Standard::Cpp11},
    {"is_void", Standard::Cpp11},
    {"is_integral", Standard::Cpp11},
    {"is_floating_point", Standard::Cpp11},
    {"is_arithmetic", Standard::Cpp11},
    {"is_signed", Standard::Cpp11},
    {"is_unsigned", Standard::Cpp11},
    {"is_class", Standard::Cpp11},
    {"is_enum", Standard::Cpp11},
    {"is_pointer", Standard::Cpp11},
    {"is_fundamental", Standard::Cpp11},
    {"is_scalar", Standard::Cpp11},
    {"is_array", Standard::Cpp11},
    {"is_lvalue_reference", Standard::Cpp11},
    {"is_rvalue_reference", Standard::Cpp11},
    {"is_reference", Standard::Cpp11},
    {"is_function", Standard::Cpp11},
    {"is_object", Standard::Cpp11},
    {"is_base_of", Standard::Cpp11},
    {"is_convertible", Standard::Cpp11},
    {"is_constructible", Standard::Cpp11},
    {"is_default_constructible", Standard::Cpp11},
    {"is_copy_constructible", Standard::Cpp11},
    {"is_move_constructible", Standard::Cpp11},
    {"is_assignable", Standard::Cpp11},
    {"is_copy_assignable", Standard::Cpp11},
    {"is_move_assignable", Standard::Cpp11},
    {"decay", Standard::Cpp11},
    {"common_type", Standard::Cpp11},
    {"make_signed", Standard::Cpp11},
    {"make_unsigned", Standard::Cpp11},
    {"underlying_type", Standard::Cpp11},
    {"declval", Standard::Cpp11},
    // C++14: the names of a namespace have its standard, unless they have their own.
    {"make_unique", Standard::Cpp14},
    {"literals", Standard::Cpp14},
    {"shared_timed_mutex", Standard::Cpp14},
    {"shared_lock", Standard::Cpp14},
    {"is_null_pointer", Standard::Cpp14},
    {"conditional_t", Standard::Cpp14},
    {"enable_if_t", Standard::Cpp14},
    {"remove_reference_t", Standard::Cpp14},
    {"remove_const_t", Standard::Cpp14},
    {"remove_cv_t", Standard::Cpp14},
    {"remove_pointer_t", Standard::Cpp14},
    {"remove_extent_t", Standard::Cpp14},
    {"add_const_t", Standard::Cpp14},
    {"add_pointer_t", Standard::Cpp14},
    {"add_lvalue_reference_t", Standard::Cpp14},
    {"add_rvalue_reference_t", Standard::Cpp14},
    {"decay_t", Standard::Cpp14},
    {"common_type_t", Standard::Cpp14},
    {"make_signed_t", Standard::Cpp14},
    {"make_unsigned_t", Standard::Cpp14},
    {"underlying_type_t", Standard::Cpp14},
    // C++17
    {"optional", Standard::Cpp17},
    {"nullopt", Standard::Cpp17},
    {"nullopt_t", Standard::Cpp17},
    {"bad_optional_access", Standard::Cpp17},
    {"variant", Standard::Cpp17},
    {"bad_variant_access", Standard::Cpp17},
    {"visit", Standard::Cpp17},
    {"get_if", Standard::Cpp17},
    {"holds_alternative", Standard::Cpp17},
    {"invoke", Standard::Cpp17},
    {"shared_mutex", Standard::Cpp17},
    {"scoped_lock", Standard::Cpp17},
    {"bool_constant", Standard::Cpp17},
    {"void_t", Standard::Cpp17},
    {"conjunction", Standard::Cpp17},
    {"disjunction", Standard::Cpp17},
    {"negation", Standard::Cpp17},
    {"conjunction_v", Standard::Cpp17},
    {"disjunction_v", Standard::Cpp17},
    {"negation_v", Standard::Cpp17},
    {"is_invocable", Standard::Cpp17},
    {"is_invocable_r", Standard::Cpp17},
    {"invoke_result", Standard::Cpp17},
    {"invoke_result_t", Standard::Cpp17},
    {"is_same_v", Standard::Cpp17},
    {"is_const_v", Standard::Cpp17},
    {"is_void_v", Standard::Cpp17},
    {"is_null_pointer_v", Standard::Cpp17},
    {"is_integral_v", Standard::Cpp17},
    {"is_floating_point_v", Standard::Cpp17},
    {"is_arithmetic_v", Standard::Cpp17},
    {"is_signed_v", Standard::Cpp17},
    {"is_unsigned_v", Standard::Cpp17},
    {"is_class_v", Standard::Cpp17},
    {"is_enum_v", Standard::Cpp17},
    {"is_pointer_v", Standard::Cpp17},
    {"is_fundamental_v", Standard::Cpp17},
    {"is_scalar_v", Standard::Cpp17},
    {"is_array_v", Standard::Cpp17},
    {"is_lvalue_reference_v", Standard::Cpp17},
    {"is_rvalue_reference_v", Standard::Cpp17},
    {"is_reference_v", Standard::Cpp17},
    {"is_function_v", Standard::Cpp17},
    {"is_object_v", Standard::Cpp17},
    {"is_base_of_v", Standard::Cpp17},
    {"is_convertible_v", Standard::Cpp17},
    {"is_constructible_v", Standard::Cpp17},
    {"is_default_constructible_v", Standard::Cpp17},
    {"is_copy_constructible_v", Standard::Cpp17},
    {"is_move_constructible_v", Standard::Cpp17},
    {"is_assignable_v", Standard::Cpp17},
    {"is_copy_assignable_v", Standard::Cpp17},
    {"is_move_assignable_v", Standard::Cpp17},
    {"is_invocable_v", Standard::Cpp17},
    {"is_invocable_r_v", Standard::Cpp17},
    // C++20
    {"same_as", Standard::Cpp20},
    {"integral", Standard::Cpp20},
    {"signed_integral", Standard::Cpp20},
    {"unsigned_integral", Standard::Cpp20},
    {"floating_point", Standard::Cpp20},
    {"convertible_to", Standard::Cpp20},
    {"derived_from", Standard::Cpp20},
    {"strong_ordering", Standard::Cpp20},
    {"weak_ordering", Standard::Cpp20},
    {"partial_ordering", Standard::Cpp20},
    {"jthread", Standard::Cpp20},
    {"stop_token", Standard::Cpp20},
    {"stop_source", Standard::Cpp20},
    {"counting_semaphore", Standard::Cpp20},
    {"binary_semaphore", Standard::Cpp20},
    {"latch", Standard::Cpp20},
    {"barrier", Standard::Cpp20},
    {"atomic::wait", Standard::Cpp20},
    {"atomic::notify_one", Standard::Cpp20},
    {"atomic::notify_all", Standard::Cpp20},
    {"atomic_flag::test", Standard::Cpp20},
    {"atomic_flag::wait", Standard::Cpp20},
    {"atomic_flag::notify_one", Standard::Cpp20},
    {"atomic_flag::notify_all", Standard::Cpp20},
    {"type_identity", Standard::Cpp20},
    {"type_identity_t", Standard::Cpp20},
    {"remove_cvref", Standard::Cpp20},
    {"remove_cvref_t", Standard::Cpp20},
    {"constructible_from", Standard::Cpp20},
    {"default_initializable", Standard::Cpp20},
    {"move_constructible", Standard::Cpp20},
    {"copy_constructible", Standard::Cpp20},
    {"swappable", Standard::Cpp20},
    {"movable", Standard::Cpp20},
    {"copyable", Standard::Cpp20},
    {"semiregular", Standard::Cpp20},
    {"equality_comparable_with", Standard::Cpp20},
    {"equality_comparable", Standard::Cpp20},
    {"totally_ordered", Standard::Cpp20},
    {"regular", Standard::Cpp20},
    {"invocable", Standard::Cpp20},
    {"predicate", Standard::Cpp20},
    // C++23: the names and, as `class::member`, members added to older classes.
    {"expected", Standard::Cpp23},
    {"unexpected", Standard::Cpp23},
    {"bad_expected_access", Standard::Cpp23},
    {"to_underlying", Standard::Cpp23},
    {"optional::and_then", Standard::Cpp23},
    {"optional::transform", Standard::Cpp23},
    {"optional::or_else", Standard::Cpp23},
};

std::map<std::string, Standard, std::less<>>& extra_entries() {
    static std::map<std::string, Standard, std::less<>> entries;  // only tests add to it
    return entries;
}

}  // namespace

std::optional<Standard> standard_of(std::string_view name) {
    const auto& extra = extra_entries();
    if (const auto it = extra.find(name); it != extra.end()) {
        return it->second;
    }
    const auto* found =
        std::find_if(std::begin(kTable), std::end(kTable), [&](const Entry& e) { return e.name == name; });
    if (found == std::end(kTable)) {
        return std::nullopt;
    }
    return found->since;
}

std::vector<std::string> names() {
    std::vector<std::string> out;
    for (const Entry& e : kTable) {
        if (e.name.find("::") == std::string_view::npos) {
            out.emplace_back(e.name);
        }
    }
    return out;
}

ScopedEntry::ScopedEntry(std::string name, Standard since) : name_(std::move(name)) {
    extra_entries()[name_] = since;
}

ScopedEntry::~ScopedEntry() {
    extra_entries().erase(name_);
}

}  // namespace cppi::library
