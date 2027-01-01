/// @file PpLexer.cpp
/// @brief Implementation of PpLexer.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/PpLexer.hpp"

#include <algorithm>
#include <array>

namespace cppi::parse {

namespace {

bool is_digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

/// Letters, `_` and every byte of a letter outside ASCII.
bool starts_name(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || static_cast<unsigned char>(c) >= 0x80;
}

bool continues_name(char c) noexcept {
    return starts_name(c) || is_digit(c);
}

bool is_blank(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f';
}

/// `L`, `u8`, `u` or `U`: what a literal can have before its quote.
bool is_encoding(std::string_view prefix) noexcept {
    return prefix == "L" || prefix == "u8" || prefix == "u" || prefix == "U";
}

/// A literal between quotes.
struct Quoted {
    /// Its length: the rest of the line if it has no closing quote.
    std::size_t length = 0;
    bool closed = false;
};

/// The literal that starts with the quote `text[0]`.
Quoted quoted(std::string_view text) noexcept {
    std::size_t i = 1;
    while (i < text.size() && text[i] != '\n') {
        if (text[i] == text[0]) {
            return {i + 1, true};
        }
        i += text[i] == '\\' && i + 1 < text.size() && text[i + 1] != '\n' ? 2U : 1U;
    }
    return {i, false};
}

/// Characters that the mark of a raw string can have.
constexpr std::size_t kLongestMark = 16;

/// Length of `"mark(...)mark"`, the part of a raw string after its `R`: the
/// rest of the program if it never closes, 0 if it is not a raw string.
std::size_t raw_length(std::string_view text) noexcept {
    const std::size_t open = text.substr(0, kLongestMark + 2).find('(');
    if (open == std::string_view::npos) {
        return 0;
    }
    const auto mark = text.substr(1, open - 1);
    if (mark.find_first_of(" )\\\"\n\t") != std::string_view::npos) {
        return 0;
    }
    for (std::size_t i = text.find(')', open); i != std::string_view::npos; i = text.find(')', i + 1)) {
        const auto rest = text.substr(i + 1);
        if (rest.starts_with(mark) && rest.substr(mark.size()).starts_with('"')) {
            return i + mark.size() + 2;
        }
    }
    return text.size();
}

/// True for what makes a literal raw: `R`, `LR`, `u8R`...
bool is_raw_prefix(std::string_view prefix) noexcept {
    return prefix.ends_with('R') && (prefix.size() == 1 || is_encoding(prefix.substr(0, prefix.size() - 1)));
}

std::size_t number_length(std::string_view text) noexcept {
    const bool hex = text.size() > 1 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X');
    std::size_t n = 1;
    while (n < text.size()) {
        const char c = text[n];
        if (c == '\'' && n + 1 < text.size() && continues_name(text[n + 1])) {
            n += 2;
            continue;
        }
        if (!continues_name(c) && c != '.') {
            break;
        }
        ++n;
        const bool exponent = c == 'p' || c == 'P' || (!hex && (c == 'e' || c == 'E'));
        if (exponent && n < text.size() && (text[n] == '+' || text[n] == '-')) {
            ++n;
        }
    }
    return n;
}

/// The punctuators of three, two and one characters.
constexpr std::array<std::string_view, 5> kThree{"<=>", "<<=", ">>=", "->*", "..."};
constexpr std::array<std::string_view, 22> kTwo{"::", "++", "--", "+=", "-=", "*=", "/=", "%=", "^=", "&=", "|=",
                                                "==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "->", ".*", "##"};
constexpr std::string_view kOne = "{}[]()<>;:,.?+-*/%^&|~!=#";

std::size_t punctuator_length(std::string_view text) noexcept {
    if (std::ranges::find(kThree, text.substr(0, 3)) != kThree.end()) {
        return 3;
    }
    if (std::ranges::find(kTwo, text.substr(0, 2)) != kTwo.end()) {
        return 2;
    }
    return kOne.find(text[0]) != std::string_view::npos ? 1 : 0;
}

}  // namespace

PpLexer::PpLexer(std::string_view source) : source_(source) {
    join_lines();
}

void PpLexer::join_lines() {
    std::size_t copied = 0;
    for (std::size_t at = source_.find('\\'); at != std::string_view::npos; at = source_.find('\\', at + 1)) {
        std::size_t end = at + 1;
        if (end < source_.size() && source_[end] == '\r') {
            ++end;
        }
        if (end >= source_.size() || source_[end] != '\n') {
            continue;
        }
        ++end;
        joined_.append(source_.substr(copied, at - copied));
        joints_.push_back(Joint{joined_.size(), end - at});
        copied = end;
    }
    if (!joints_.empty()) {
        joined_.append(source_.substr(copied));
    }
}

std::uint32_t PpLexer::in_source(std::size_t at) noexcept {
    while (next_joint_ < joints_.size() && joints_[next_joint_].at <= at) {
        removed_ += joints_[next_joint_].length;
        ++next_joint_;
    }
    return static_cast<std::uint32_t>(at + removed_);
}

SourceLocation PpLexer::locate(std::uint32_t byte) noexcept {
    for (; located_ < byte; ++located_) {
        if (source_[located_] == '\n') {
            ++line_;
            line_start_ = located_ + 1;
        }
    }
    return {line_, byte - line_start_ + 1};
}

std::vector<PpToken> PpLexer::run() {
    const std::string_view text = joints_.empty() ? source_ : std::string_view(joined_);
    std::vector<PpToken> out;
    out.reserve(text.size() / 3 + 1);
    bool space = false;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::string_view rest = text.substr(at);
        if (is_blank(rest[0])) {
            space = true;
            ++at;
            continue;
        }
        if (rest.starts_with("//")) {
            space = true;
            at += std::min(rest.find('\n'), rest.size());
            continue;
        }
        if (rest.starts_with("/*")) {
            space = true;
            const std::size_t close = rest.find("*/", 2);
            at += close == std::string_view::npos ? rest.size() : close + 2;
            continue;
        }
        const Read token = rest[0] == '\n' ? Read{PpKind::Newline, 1} : read(rest);
        PpToken t;
        t.kind = token.kind;
        t.space = space;
        t.text = rest.substr(0, token.length);
        t.begin = in_source(at);
        t.place.begin = locate(t.begin);
        t.end = in_source(at + token.length - 1) + 1;
        t.place.end = token.kind == PpKind::Newline ? t.place.begin : locate(t.end);
        out.push_back(t);
        at += token.length;
        space = false;
    }
    PpToken end;
    end.begin = end.end = static_cast<std::uint32_t>(source_.size());
    end.place.begin = end.place.end = locate(end.begin);
    out.push_back(end);
    return out;
}

PpLexer::Read PpLexer::read(std::string_view text) noexcept {
    const char c = text[0];
    if (starts_name(c)) {
        std::size_t n = 1;
        while (n < text.size() && continues_name(text[n])) {
            ++n;
        }
        if (n < text.size() && (text[n] == '"' || text[n] == '\'')) {
            const auto prefix = text.substr(0, n);
            if (text[n] == '"' && is_raw_prefix(prefix)) {
                if (const std::size_t length = raw_length(text.substr(n)); length > 0) {
                    return {PpKind::String, n + length};
                }
            } else if (is_encoding(prefix)) {
                if (const Quoted literal = quoted(text.substr(n)); literal.closed) {
                    return {text[n] == '"' ? PpKind::String : PpKind::Character, n + literal.length};
                }
            }
        }
        return {PpKind::Identifier, n};
    }
    if (is_digit(c) || (c == '.' && text.size() > 1 && is_digit(text[1]))) {
        return {PpKind::Number, number_length(text)};
    }
    if (c == '"' || c == '\'') {
        const Quoted literal = quoted(text);
        if (!literal.closed) {
            return {PpKind::Other, literal.length};
        }
        return {c == '"' ? PpKind::String : PpKind::Character, literal.length};
    }
    if (const std::size_t length = punctuator_length(text); length > 0) {
        return {PpKind::Punctuator, length};
    }
    return {PpKind::Other, 1};
}

bool PpLexer::meet(const PpToken& left, const PpToken& right) {
    if (left.text.empty() || right.text.empty()) {
        return false;
    }
    const char next = right.text[0];
    if (left.kind == PpKind::Identifier) {
        return continues_name(next) ||
               ((next == '"' || next == '\'') && (is_encoding(left.text) || is_raw_prefix(left.text)));
    }
    if (left.kind != PpKind::Number && left.kind != PpKind::Punctuator) {
        return false;
    }
    std::string both(left.text);
    both.append(right.text.substr(0, 2));
    return both.starts_with("//") || both.starts_with("/*") || read(both).length > left.text.size();
}

}  // namespace cppi::parse
