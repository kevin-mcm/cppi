/// @file SourceMap.cpp
/// @brief Implementation of SourceMap.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/SourceMap.hpp"

#include "parse/PpLexer.hpp"
#include "support/DiagnosticFactory.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

namespace cppi::parse {

namespace {

/// Characters that a note shows of what a macro wrote.
constexpr std::size_t kLongestText = 160;

/// Positions in the order of the text.
bool before(SourceLocation a, SourceLocation b) noexcept {
    return std::tie(a.line, a.column) < std::tie(b.line, b.column);
}

bool inside(SourceRange inner, SourceRange outer) noexcept {
    return !before(inner.begin, outer.begin) && !before(outer.end, inner.end);
}

/// The name that starts at a place of the program.
std::string_view name_at(std::string_view source, SourceLocation at) noexcept {
    std::size_t line_start = 0;
    for (std::uint32_t line = 1; line < at.line; ++line) {
        line_start = source.find('\n', line_start);
        if (line_start == std::string_view::npos) {
            return {};
        }
        ++line_start;
    }
    const std::size_t begin = line_start + at.column - 1;
    return begin < source.size() ? source.substr(begin, PpLexer::read(source.substr(begin)).length)
                                 : std::string_view{};
}

}  // namespace

bool SourceMap::is_outer(const Part& part) noexcept {
    return !part.copied && part.place == part.use;
}

void SourceMap::add_copy(SourceLocation at, std::uint32_t length, std::uint32_t column) {
    Part part;
    part.line = at.line;
    part.begin = at.column;
    part.end = at.column + length;
    part.copied = true;
    part.place.begin = part.place.end = {at.line, column};
    part.use = {part.place.begin, {at.line, column + length}};
    part.outer = parts_.empty() ? 0 : parts_.back().outer + (is_outer(parts_.back()) ? 1 : 0);
    parts_.push_back(part);
}

void SourceMap::add_piece(const Piece& piece) {
    if (!parts_.empty()) {
        // What the same body wrote in a row is one part.
        Part& last = parts_.back();
        if (piece.written && last.written && last.line == piece.at.line && last.place == piece.place &&
            last.use == piece.use) {
            last.end = piece.at.column + piece.length;
            return;
        }
    }
    Part part;
    part.line = piece.at.line;
    part.begin = piece.at.column;
    part.end = piece.at.column + piece.length;
    part.offset = piece.offset;
    part.written = piece.written;
    part.place = piece.place;
    part.use = piece.use;
    part.outer = parts_.empty() ? 0 : parts_.back().outer + (is_outer(parts_.back()) ? 1 : 0);
    parts_.push_back(part);
}

const SourceMap::Part* SourceMap::part_before(SourceLocation at, bool or_at) const noexcept {
    const auto after = std::ranges::partition_point(parts_, [&](const Part& p) {
        const SourceLocation start{p.line, p.begin};
        return before(start, at) || (or_at && start == at);
    });
    if (after == parts_.begin() || std::prev(after)->line != at.line) {
        return nullptr;
    }
    return &*std::prev(after);
}

SourceRange SourceMap::original(SourceRange range) const noexcept {
    if (parts_.empty()) {
        return range;
    }
    const auto copied_from = [](const Part& part, std::uint32_t column) {
        return SourceLocation{part.line, part.place.begin.column + (column - part.begin)};
    };
    if (range.begin == range.end) {  // between two tokens: after the one at the left
        if (const Part* left = part_before(range.begin, false)) {
            range.begin = range.end = left->copied ? copied_from(*left, range.begin.column) : left->place.end;
        }
        return range;
    }
    const Part* first = part_before(range.begin, true);
    const Part* last = part_before(range.end, false);
    const bool from_macro = first != nullptr && !first->copied;
    const bool to_macro = last != nullptr && !last->copied;
    if (from_macro && to_macro && first->use == last->use) {
        // All of it in the arguments: as they are written there.
        const bool outer = last->outer + (is_outer(*last) ? 1 : 0) > first->outer;
        if (!outer && !before(last->place.end, first->place.begin)) {
            return {first->place.begin, last->place.end};
        }
        return first->use;
    }
    if (first != nullptr) {
        range.begin = from_macro ? first->use.begin : copied_from(*first, range.begin.column);
    }
    if (last != nullptr) {
        range.end = to_macro ? last->use.end : copied_from(*last, range.end.column);
    }
    return range;
}

const SourceMap::Part* SourceMap::behind(SourceRange range) const noexcept {
    const auto about = [&](const Part& part) {
        if (!part.written) {
            return false;
        }
        const SourceRange place = part.place;
        if (range.begin == range.end) {  // something is missing there
            return before(place.begin, range.begin) && !before(place.end, range.begin);
        }
        // Not every macro in a long construct: one in its only line, or the one that wrote all of it.
        return (inside(place, range) && range.begin.line == range.end.line) ||
               (inside(range, place) && (range.begin == place.begin || range.end == place.end));
    };
    const auto first =
        std::ranges::partition_point(parts_, [&](const Part& p) { return p.use.end.line < range.begin.line; });
    for (auto it = first; it != parts_.end() && it->use.begin.line <= range.end.line; ++it) {
        if (about(*it)) {
            return &*it;
        }
    }
    return nullptr;
}

std::string_view SourceMap::written_around(const Part& part, std::string_view text) const noexcept {
    const auto same = [&](const Part& other) {
        return !other.copied && other.line == part.line && other.use == part.use && inside(other.place, part.place);
    };
    const Part* first = &part;
    while (first != parts_.data() && same(*(first - 1))) {
        --first;
    }
    const Part* last = &part;
    while (last + 1 != parts_.data() + parts_.size() && same(*(last + 1))) {
        ++last;
    }
    return text.substr(first->offset, last->offset - first->offset + (last->end - last->begin));
}

void SourceMap::explain(std::vector<Diagnostic>& diagnostics, std::string_view source, std::string_view text) const {
    if (parts_.empty()) {
        return;
    }
    std::vector<Diagnostic> out;
    out.reserve(diagnostics.size());
    for (Diagnostic& d : diagnostics) {
        const Part* part = d.severity == Severity::Note ? nullptr : behind(d.range);
        out.push_back(std::move(d));
        if (part == nullptr) {
            continue;
        }
        std::string shown(written_around(*part, text));
        if (shown.size() > kLongestText) {
            shown.resize(kLongestText);
            shown.append("...");
        }
        out.push_back(detail::DiagnosticFactory::expanded_from(part->place, name_at(source, part->place.begin), shown));
    }
    diagnostics = std::move(out);
}

}  // namespace cppi::parse
