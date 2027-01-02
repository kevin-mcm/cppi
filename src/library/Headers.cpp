/// @file Headers.cpp
/// @brief Implementation of Headers.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/Headers.hpp"

#include <algorithm>
#include <iterator>

namespace cppi::library {

namespace {

/// The limits of cppi's types, which are those of 64-bit Linux.
constexpr std::string_view kLimits = R"(CHAR_BIT 8
SCHAR_MIN (-128)
SCHAR_MAX 127
UCHAR_MAX 255
CHAR_MIN (-128)
CHAR_MAX 127
SHRT_MIN (-32768)
SHRT_MAX 32767
USHRT_MAX 65535
INT_MIN (-2147483647 - 1)
INT_MAX 2147483647
UINT_MAX 4294967295U
LONG_MIN (-9223372036854775807L - 1L)
LONG_MAX 9223372036854775807L
ULONG_MAX 18446744073709551615UL
LLONG_MIN (-9223372036854775807LL - 1LL)
LLONG_MAX 9223372036854775807LL
ULLONG_MAX 18446744073709551615ULL
)";

constexpr std::string_view kDoubles = R"(DBL_MIN 2.2250738585072014e-308
DBL_MAX 1.7976931348623157e+308
DBL_EPSILON 2.2204460492503131e-16
DBL_DIG 15
)";

constexpr std::string_view kExits = R"(EXIT_SUCCESS 0
EXIT_FAILURE 1
)";

constexpr std::string_view kAtomicFlag = "ATOMIC_FLAG_INIT {}\n";

constexpr std::string_view kAssert = "assert(condition) __cppi_assert(static_cast<bool>(condition), #condition)\n";
constexpr std::string_view kNoAssert = "assert(condition) __cppi_assert(true, \"\")\n";

struct Header {
    std::string_view name;
    Standard since;
    std::string_view macros;
};

constexpr Header kHeaders[] = {
    {"algorithm", Standard::Cpp98, {}},
    {"any", Standard::Cpp17, {}},
    {"array", Standard::Cpp11, {}},
    {"assert.h", Standard::Cpp98, kAssert},
    {"atomic", Standard::Cpp11, kAtomicFlag},
    {"barrier", Standard::Cpp20, {}},
    {"cassert", Standard::Cpp98, kAssert},
    {"cctype", Standard::Cpp98, {}},
    {"cfloat", Standard::Cpp98, kDoubles},
    {"chrono", Standard::Cpp11, {}},
    {"climits", Standard::Cpp98, kLimits},
    {"cmath", Standard::Cpp98, {}},
    {"compare", Standard::Cpp20, {}},
    {"concepts", Standard::Cpp20, {}},
    {"condition_variable", Standard::Cpp11, {}},
    {"cstddef", Standard::Cpp98, {}},
    {"cstdlib", Standard::Cpp98, kExits},
    {"cstring", Standard::Cpp98, {}},
    {"ctype.h", Standard::Cpp98, {}},
    {"deque", Standard::Cpp98, {}},
    {"exception", Standard::Cpp98, {}},
    {"expected", Standard::Cpp23, {}},
    {"float.h", Standard::Cpp98, kDoubles},
    {"format", Standard::Cpp20, {}},
    {"functional", Standard::Cpp98, {}},
    {"initializer_list", Standard::Cpp11, {}},
    {"iomanip", Standard::Cpp98, {}},
    {"ios", Standard::Cpp98, {}},
    {"iostream", Standard::Cpp98, {}},
    {"istream", Standard::Cpp98, {}},
    {"iterator", Standard::Cpp98, {}},
    {"latch", Standard::Cpp20, {}},
    {"limits", Standard::Cpp98, {}},
    {"limits.h", Standard::Cpp98, kLimits},
    {"list", Standard::Cpp98, {}},
    {"map", Standard::Cpp98, {}},
    {"math.h", Standard::Cpp98, {}},
    {"memory", Standard::Cpp98, {}},
    {"mutex", Standard::Cpp11, {}},
    {"numbers", Standard::Cpp20, {}},
    {"numeric", Standard::Cpp98, {}},
    {"optional", Standard::Cpp17, {}},
    {"ostream", Standard::Cpp98, {}},
    {"print", Standard::Cpp23, {}},
    {"queue", Standard::Cpp98, {}},
    {"ratio", Standard::Cpp11, {}},
    {"semaphore", Standard::Cpp20, {}},
    {"set", Standard::Cpp98, {}},
    {"shared_mutex", Standard::Cpp14, {}},
    {"span", Standard::Cpp20, {}},
    {"sstream", Standard::Cpp98, {}},
    {"stack", Standard::Cpp98, {}},
    {"stdexcept", Standard::Cpp98, {}},
    {"stdlib.h", Standard::Cpp98, kExits},
    {"stop_token", Standard::Cpp20, {}},
    {"string", Standard::Cpp98, {}},
    {"string.h", Standard::Cpp98, {}},
    {"string_view", Standard::Cpp17, {}},
    {"system_error", Standard::Cpp11, {}},
    {"thread", Standard::Cpp11, {}},
    {"tuple", Standard::Cpp11, {}},
    {"type_traits", Standard::Cpp11, {}},
    {"typeinfo", Standard::Cpp98, {}},
    {"unordered_map", Standard::Cpp11, {}},
    {"unordered_set", Standard::Cpp11, {}},
    {"utility", Standard::Cpp98, {}},
    {"variant", Standard::Cpp17, {}},
    {"vector", Standard::Cpp98, {}},
};

const Header* find(std::string_view name) noexcept {
    const auto* const found = std::ranges::find(kHeaders, name, &Header::name);
    return found == std::end(kHeaders) ? nullptr : found;
}

}  // namespace

bool Headers::has(std::string_view name, Standard standard) noexcept {
    const Header* header = find(name);
    return header != nullptr && header->since <= standard;
}

std::string_view Headers::macros(std::string_view name, bool ndebug) noexcept {
    const Header* header = find(name);
    if (header == nullptr) {
        return {};
    }
    return ndebug && header->macros == kAssert ? kNoAssert : header->macros;
}

}  // namespace cppi::library
