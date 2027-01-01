/// @file LibraryParts.cpp
/// @brief Implementation of LibraryParts.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <algorithm>
#include <array>
#include <cctype>

namespace cppi::library {

namespace {

bool is_word(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

/// True if what comes before `at` in `source` is `.` or `->`: the word there is a member of an object.
bool after_an_object(std::string_view source, std::size_t at) {
    while (at > 0 && std::isspace(static_cast<unsigned char>(source[at - 1])) != 0) {
        --at;
    }
    const std::string_view before = source.substr(0, at);
    return (before.ends_with('.') && !before.ends_with("...")) || before.ends_with("->");
}

bool names(const LibraryPart& part, std::string_view word) {
    return std::ranges::binary_search(part.names, word) || (part.also != nullptr && part.also(word));
}

}  // namespace

std::span<const LibraryPart> LibraryParts::all() noexcept {
    static const std::array kParts{algorithms(), callables(),   pointers(), values(),
                                   sequences(),  associative(), types(),    concurrency()};
    return kParts;
}

std::vector<std::size_t> LibraryParts::needed_by(std::string_view source) {
    const std::span<const LibraryPart> parts = all();
    std::vector<bool> needed(parts.size(), false);
    for (std::size_t begin = 0; begin < source.size();) {
        if (!is_word(source[begin])) {
            ++begin;
            continue;
        }
        std::size_t end = begin;
        while (end < source.size() && is_word(source[end])) {
            ++end;
        }
        const std::string_view word = source.substr(begin, end - begin);
        for (std::size_t i = 0; i < parts.size(); ++i) {
            needed[i] = needed[i] || (names(parts[i], word) && !after_an_object(source, begin));
        }
        begin = end;
    }
    std::vector<std::size_t> out;
    for (std::size_t i = parts.size(); i-- > 0;) {  // each one comes after those that it uses
        if (!needed[i]) {
            continue;
        }
        out.push_back(i);
        for (std::size_t other = 0; other < i; ++other) {
            needed[other] =
                needed[other] || std::ranges::find(parts[i].uses, parts[other].topic) != parts[i].uses.end();
        }
    }
    std::ranges::reverse(out);
    return out;
}

}  // namespace cppi::library
