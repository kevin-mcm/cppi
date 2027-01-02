/// @file LibraryParts.cpp
/// @brief Implementation of LibraryParts.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include "library/LibraryStandards.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string>

namespace cppi::library {

namespace {

bool is_word(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

/// `text` without the spaces at its end.
std::string_view up_to_last(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
        text.remove_suffix(1);
    }
    return text;
}

/// `text` without the spaces at its beginning.
std::string_view from_first(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
        text.remove_prefix(1);
    }
    return text;
}

/// True if `before`, what goes before a word, ends in `.` or `->`: the word is a member of an object.
bool after_an_object(std::string_view before) {
    return (before.ends_with('.') && !before.ends_with("...")) || before.ends_with("->");
}

/// True if `after`, what follows a word, calls it with something.
bool takes_something(std::string_view after) {
    after = from_first(after);
    return after.starts_with('(') && !from_first(after.substr(1)).starts_with(')');
}

/// True if the program has `using namespace std;`.
bool brings_std(std::string_view source) {
    for (std::size_t at = 0; (at = source.find("namespace", at)) != std::string_view::npos; ++at) {
        const std::string_view name = from_first(source.substr(at + 9));
        if (name.starts_with("std") && from_first(name.substr(3)).starts_with(';') &&
            up_to_last(source.substr(0, at)).ends_with("using")) {
            return true;
        }
    }
    return false;
}

/// A word of a program, and how it is there.
struct Word {
    std::string_view text;
    bool member = false;  ///< of an object
    bool called = false;  ///< with something
    bool std = false;     ///< after `::`, `<<` or `>>`
};

bool names(const LibraryPart& part, const Word& word, std::optional<Standard> brought) {
    const auto has = [&](std::string_view name) { return std::ranges::binary_search(part.names, name); };
    const bool has_marks = !part.names.empty() && !is_word(part.names.front().front());
    if (word.member) {
        return has_marks && word.called && has("." + std::string(word.text) + "(");
    }
    return has(word.text) || (part.also != nullptr && part.also(word.text)) ||
           (has_marks && has("<<" + std::string(word.text)) &&
            (word.std || (brought && standard_of(word.text).value_or(Standard::Cpp98) <= *brought)));
}

}  // namespace

std::span<const LibraryPart> LibraryParts::all() noexcept {
    static const std::array kParts{iterators(),  operators(), algorithms(), callables(),   pointers(),  values(),
                                   functions(),  numbers(),   texts(),      streams(),     formats(),   sequences(),
                                   containers(), lists(),     deques(),     associative(), unordered(), types(),
                                   anything(),   spans(),     concurrency()};
    return kParts;
}

bool LibraryParts::is_of_c(std::string_view name) noexcept {
    return std::ranges::binary_search(functions().names, name);
}

std::vector<std::size_t> LibraryParts::needed_by(std::string_view source, Standard standard) {
    const std::optional<Standard> brought = brings_std(source) ? std::optional(standard) : std::nullopt;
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
        const std::string_view before = up_to_last(source.substr(0, begin));
        Word word{.text = source.substr(begin, end - begin), .member = after_an_object(before)};
        word.called = word.member && takes_something(source.substr(end));
        word.std = before.ends_with("::") || before.ends_with("<<") || before.ends_with(">>");
        for (std::size_t i = 0; i < parts.size(); ++i) {
            needed[i] = needed[i] || names(parts[i], word, brought);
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
