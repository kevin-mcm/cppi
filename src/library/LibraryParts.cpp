/// @file LibraryParts.cpp
/// @brief Implementation of LibraryParts.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>
#include <cctype>

namespace cppi::library {

namespace {

bool is_word(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

}  // namespace

std::span<const LibraryPart> LibraryParts::all() noexcept {
    static const std::array kParts{types(), concurrency()};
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
            needed[i] = needed[i] || parts[i].names(word);
        }
        begin = end;
    }
    std::vector<std::size_t> out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (needed[i]) {
            out.push_back(i);
        }
    }
    return out;
}

}  // namespace cppi::library
