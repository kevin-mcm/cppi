/// @file MemberLookup.cpp
/// @brief Implementation of MemberLookup.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/MemberLookup.hpp"

#include <algorithm>
#include <string>

namespace cppi::sema {

namespace {

ast::Access weaker(ast::Access a, ast::Access b) {
    return static_cast<std::uint8_t>(a) > static_cast<std::uint8_t>(b) ? a : b;
}

}  // namespace

void MemberLookup::search(std::uint32_t record, std::string_view name, ast::Access path_access,
                          std::optional<std::uint32_t> heir, std::vector<MemberResult>& found) const {
    const RecordInfo& info = types_.record_at(record);
    for (const FieldInfo& f : info.fields) {
        if (f.name == name) {
            found.push_back(MemberResult{MemberResult::Kind::Field, record, &f, nullptr, weaker(f.access, path_access),
                                         f.access == ast::Access::Private ? record : heir.value_or(record)});
            return;
        }
    }
    if (auto it = info.methods.find(name); it != info.methods.end()) {
        found.push_back(MemberResult{MemberResult::Kind::Methods, record, nullptr, &it->second, path_access,
                                     heir.value_or(record)});
        return;
    }
    const std::size_t first = found.size();
    for (const BaseInfo& base : info.bases) {
        // Private members of a base stay private to it; its public members
        // become as accessible as the inheritance allows.
        search(base.record, name, weaker(path_access, base.access),
               base.access == ast::Access::Private ? std::optional(record) : heir, found);
    }
    if (const auto taken = info.taken.find(name); taken != info.taken.end()) {  // `using Base::size;`
        for (std::size_t i = first; i < found.size(); ++i) {
            found[i].access = weaker(taken->second, path_access);
            found[i].holder = taken->second == ast::Access::Private ? record : heir.value_or(record);
        }
    }
}

MemberResult MemberLookup::find(std::uint32_t record, std::string_view name) const {
    std::vector<MemberResult> found;
    search(record, name, ast::Access::Public, std::nullopt, found);
    if (found.empty()) {
        return {};
    }
    MemberResult first = found.front();
    for (const MemberResult& other : found) {
        if (other.owner == first.owner) {
            // Reached through two paths: one subobject if every path is virtual.
            if (other.owner != record) {
                auto path = hierarchy_.find_base(record, other.owner);
                if (path && path->ambiguous) {
                    return MemberResult{MemberResult::Kind::Ambiguous};
                }
            }
            continue;
        }
        return MemberResult{MemberResult::Kind::Ambiguous};
    }
    if (first.owner != record) {
        auto path = hierarchy_.find_base(record, first.owner);
        if (path && path->ambiguous) {
            return MemberResult{MemberResult::Kind::Ambiguous};
        }
    }
    return first;
}

std::vector<std::string> MemberLookup::names(std::uint32_t record) const {
    std::vector<std::string> out;
    const RecordInfo& info = types_.record_at(record);
    out.reserve(info.fields.size());
    for (const FieldInfo& f : info.fields) {
        out.push_back(f.name);
    }
    for (const auto& [name, ids] : info.methods) {
        out.push_back(name);
    }
    for (const BaseInfo& base : info.bases) {
        auto more = names(base.record);
        out.insert(out.end(), more.begin(), more.end());
    }
    return out;
}

bool MemberLookup::accessible(ast::Access access, std::uint32_t owner, std::optional<std::uint32_t> context,
                              std::span<const std::uint32_t> friend_of) const {
    if (access == ast::Access::Public) {
        return true;
    }
    // A friend of a class can use what the class can, and what it inherits.
    const auto reaches = [&](std::uint32_t user) {
        return user == owner || (access == ast::Access::Protected && hierarchy_.find_base(user, owner));
    };
    // A lambda or a local class can use what the function around it can.
    for (auto user = context; user; user = types_.record_at(*user).enclosing) {
        if (reaches(*user) || std::ranges::any_of(types_.record_at(*user).friend_of, reaches)) {
            return true;
        }
    }
    return std::ranges::any_of(friend_of, reaches);
}

}  // namespace cppi::sema
