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
    // C++14: the names of a namespace have its standard, unless they have their own.
    {"make_unique", Standard::Cpp14},
    {"literals", Standard::Cpp14},
    {"shared_timed_mutex", Standard::Cpp14},
    {"shared_lock", Standard::Cpp14},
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
