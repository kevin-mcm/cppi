/// @file TypeTable.cpp
/// @brief Implementation of TypeTable.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/TypeTable.hpp"

#include <algorithm>
#include <utility>

namespace cppi::sema {

TypeTable::TypeTable() {
    for (const TypeKind k : {TypeKind::Error, TypeKind::Void, TypeKind::Bool, TypeKind::Char, TypeKind::Int,
                             TypeKind::Long, TypeKind::Double, TypeKind::Nullptr, TypeKind::Short, TypeKind::UChar,
                             TypeKind::UShort, TypeKind::UInt, TypeKind::ULong}) {
        types_.push_back(TypeInfo{k, 0, false, 0, 0});
    }
}

TypeRef TypeTable::intern(TypeInfo info) {
    const auto key = std::tuple{info.kind, info.target, info.target_const, info.count, info.decl};
    if (auto it = interned_.find(key); it != interned_.end()) {
        return it->second;
    }
    const auto ref = static_cast<TypeRef>(types_.size());
    info.depth = types_[info.target].depth + 1;
    types_.push_back(info);
    interned_.emplace(key, ref);
    return ref;
}

TypeRef TypeTable::pointer_to(TypeRef target, bool target_const) {
    return intern(TypeInfo{TypeKind::Pointer, target, target_const, 0, 0});
}

TypeRef TypeTable::reference_to(TypeRef target, bool target_const, bool rvalue) {
    return intern(TypeInfo{TypeKind::Reference, target, target_const, rvalue ? 1U : 0U, 0});
}

TypeRef TypeTable::template_value(TypeRef type, std::int64_t value) {
    const auto bits = static_cast<std::uint64_t>(value);
    return intern(TypeInfo{TypeKind::TemplateValue, type, false, static_cast<std::uint32_t>(bits),
                           static_cast<std::uint32_t>(bits >> 32)});
}

std::int64_t TypeTable::template_value_of(TypeRef value) const {
    const TypeInfo& t = types_[value];
    return static_cast<std::int64_t>((std::uint64_t{t.decl} << 32) | t.count);
}

TypeRef TypeTable::const_of(TypeRef type) {
    return is_const(type) || is_reference(type) ? type : intern(TypeInfo{TypeKind::Const, type, false, 0, 0});
}

TypeRef TypeTable::pack_of(const std::vector<TypeRef>& elements) {
    if (const auto it = pack_types_.find(elements); it != pack_types_.end()) {
        return it->second;
    }
    std::uint32_t depth = 0;
    for (const TypeRef element : elements) {
        depth = std::max(depth, types_[element].depth);
    }
    const auto ref = static_cast<TypeRef>(types_.size());
    types_.push_back(TypeInfo{TypeKind::Pack, 0, false, 0, static_cast<std::uint32_t>(packs_.size()), depth});
    packs_.push_back(elements);
    pack_types_.emplace(elements, ref);
    return ref;
}

TypeRef TypeTable::function_type(TypeRef result, const std::vector<TypeRef>& params) {
    auto key = std::pair{result, params};
    if (auto it = function_types_.find(key); it != function_types_.end()) {
        return it->second;
    }
    const auto ref = static_cast<TypeRef>(types_.size());
    std::uint32_t depth = types_[result].depth;
    for (const TypeRef param : params) {
        depth = std::max(depth, types_[param].depth);
    }
    types_.push_back(
        TypeInfo{TypeKind::Function, 0, false, 0, static_cast<std::uint32_t>(signatures_.size()), depth + 1});
    signatures_.push_back(key);
    function_types_.emplace(std::move(key), ref);
    return ref;
}

TypeRef TypeTable::array_of(TypeRef element, std::uint32_t count) {
    return intern(TypeInfo{TypeKind::Array, element, false, count, 0});
}

TypeRef TypeTable::add_enum(EnumInfo info) {
    const auto ref = static_cast<TypeRef>(types_.size());
    types_.push_back(TypeInfo{TypeKind::Enum, 0, false, 0, static_cast<std::uint32_t>(enums_.size())});
    enums_.push_back(std::move(info));
    return ref;
}

TypeRef TypeTable::add_record(RecordInfo info, std::uint32_t depth) {
    const auto ref = static_cast<TypeRef>(types_.size());
    types_.push_back(TypeInfo{TypeKind::Record, 0, false, 0, static_cast<std::uint32_t>(records_.size()), depth});
    records_.push_back(std::move(info));
    record_types_.push_back(ref);
    return ref;
}

std::optional<TypeRef> TypeTable::from_host(TypeId id) const {
    if (id == types::Void) return kVoid;
    if (id == types::Bool) return kBool;
    if (id == types::Char) return kChar;
    if (id == types::Int) return kInt;
    if (id == types::Long) return kLong;
    if (id == types::Double) return kDouble;
    if (auto it = host_enums_.find(id.value); it != host_enums_.end()) {
        return it->second;
    }
    return std::nullopt;
}

std::optional<TypeId> TypeTable::to_host(TypeRef type) const {
    switch (kind(type)) {
        case TypeKind::Void: return types::Void;
        case TypeKind::Bool: return types::Bool;
        case TypeKind::Char: return types::Char;
        case TypeKind::Int: return types::Int;
        case TypeKind::Long: return types::Long;
        case TypeKind::Double: return types::Double;
        case TypeKind::Enum: return enum_info(type).host_id;
        default: return std::nullopt;
    }
}

void TypeTable::map_host_enum(TypeId id, TypeRef type) {
    host_enums_[id.value] = type;
}

std::string TypeTable::name(TypeRef type) const {
    const TypeInfo& t = types_[type];
    switch (t.kind) {
        case TypeKind::Error: return "<error>";
        case TypeKind::Void: return "void";
        case TypeKind::Bool: return "bool";
        case TypeKind::Char: return "char";
        case TypeKind::Int: return "int";
        case TypeKind::Long: return "long";
        case TypeKind::Double: return "double";
        case TypeKind::Short: return "short";
        case TypeKind::UChar: return "unsigned char";
        case TypeKind::UShort: return "unsigned short";
        case TypeKind::UInt: return "unsigned int";
        case TypeKind::ULong: return "unsigned long";
        case TypeKind::Nullptr: return "std::nullptr_t";
        case TypeKind::Enum: return enums_[t.decl].name;
        case TypeKind::Record: return records_[t.decl].name;
        case TypeKind::Array:
            return name(t.target) + "[" + (t.count == 0 ? std::string() : std::to_string(t.count)) + "]";
        case TypeKind::Pointer:
            if (types_[t.target].kind == TypeKind::Function) {
                const auto& [result, params] = signature(t.target);
                std::string out = name(result) + " (*)(";
                for (std::size_t i = 0; i < params.size(); ++i) {
                    out += (i > 0 ? ", " : "") + name(params[i]);
                }
                return out + ")";
            }
            return (t.target_const ? "const " : "") + name(t.target) + "*";
        case TypeKind::Function: {
            const auto& [result, params] = signature(type);
            std::string out = name(result) + "(";
            for (std::size_t i = 0; i < params.size(); ++i) {
                out += (i > 0 ? ", " : "") + name(params[i]);
            }
            return out + ")";
        }
        case TypeKind::Reference:
            return (t.target_const ? "const " : "") + name(t.target) + (t.count == 1 ? "&&" : "&");
        case TypeKind::TemplateValue: {
            const std::int64_t value = template_value_of(type);
            if (types_[t.target].kind == TypeKind::Bool) {
                return value != 0 ? "true" : "false";
            }
            return std::to_string(value);
        }
        case TypeKind::Const: return is_pointer(t.target) ? name(t.target) + " const" : "const " + name(t.target);
        case TypeKind::Pack: {
            std::string out;
            for (const TypeRef element : packs_[t.decl]) {
                out += (out.empty() ? "" : ", ") + name(element);
            }
            return out;
        }
    }
    return "<error>";
}

std::uint32_t TypeTable::cells(TypeRef type) const {
    const TypeInfo& t = types_[type];
    switch (t.kind) {
        case TypeKind::Error:
        case TypeKind::Void:
        case TypeKind::Function:
        case TypeKind::Pack:
        case TypeKind::TemplateValue: return 0;
        case TypeKind::Const: return cells(t.target);
        case TypeKind::Array: return t.count * cells(t.target);
        case TypeKind::Record: return records_[t.decl].size;
        default: return 1;
    }
}

bool TypeTable::plain_init(TypeRef t) const {
    while (is_array(t)) {
        t = types_[t].target;
    }
    return !is_record(t) || records_[types_[t].decl].plain_init;
}

std::uint32_t TypeTable::byte_size(TypeRef type) const {
    const TypeInfo& t = types_[type];
    switch (t.kind) {
        case TypeKind::Error:
        case TypeKind::TemplateValue:
        case TypeKind::Function:
        case TypeKind::Pack:
        case TypeKind::Void: return 0;
        case TypeKind::Const: return byte_size(t.target);
        case TypeKind::Bool:
        case TypeKind::Char:
        case TypeKind::UChar: return 1;
        case TypeKind::Short:
        case TypeKind::UShort: return 2;
        case TypeKind::Int:
        case TypeKind::UInt: return 4;
        case TypeKind::Enum: return byte_size(enums_[t.decl].underlying);
        case TypeKind::Long:
        case TypeKind::ULong:
        case TypeKind::Double:
        case TypeKind::Nullptr:
        case TypeKind::Pointer:
        case TypeKind::Reference: return 8;
        case TypeKind::Array: return t.count * byte_size(t.target);
        case TypeKind::Record: return records_[t.decl].byte_size;
    }
    return 0;
}

std::uint32_t TypeTable::byte_align(TypeRef type) const {
    const TypeInfo& t = types_[type];
    switch (t.kind) {
        case TypeKind::Const:
        case TypeKind::Array: return byte_align(t.target);
        case TypeKind::Record: return records_[t.decl].byte_align;
        default: {
            const std::uint32_t size = byte_size(type);
            return size == 0 ? 1 : size;
        }
    }
}

std::uint32_t TypeTable::integer_bits(TypeKind k) {
    switch (k) {
        case TypeKind::Bool: return 1;
        case TypeKind::Char:
        case TypeKind::UChar: return 8;
        case TypeKind::Short:
        case TypeKind::UShort: return 16;
        case TypeKind::Int:
        case TypeKind::UInt:
        case TypeKind::Enum: return 32;
        case TypeKind::Long:
        case TypeKind::ULong: return 64;
        default: return 0;
    }
}

bool TypeTable::holds(TypeKind k, std::int64_t value) {
    if (k == TypeKind::Bool) {
        return value == 0 || value == 1;
    }
    const std::uint32_t bits = integer_bits(k);
    if (bits == 0 || bits >= 64) {
        return value >= 0 || !is_unsigned_kind(k);
    }
    if (is_unsigned_kind(k)) {
        return value >= 0 && value < (std::int64_t{1} << bits);
    }
    const std::int64_t half = std::int64_t{1} << (bits - 1);
    return value >= -half && value < half;
}

bool TypeTable::is_integral(TypeRef t) const {
    switch (kind(t)) {
        case TypeKind::Bool:
        case TypeKind::Char:
        case TypeKind::Int:
        case TypeKind::Long:
        case TypeKind::Short:
        case TypeKind::UChar:
        case TypeKind::UShort:
        case TypeKind::UInt:
        case TypeKind::ULong: return true;
        case TypeKind::Enum: return !enum_info(t).scoped;
        default: return false;
    }
}

bool TypeTable::is_arithmetic(TypeRef t) const {
    return is_integral(t) || kind(t) == TypeKind::Double;
}

bool TypeTable::is_scalar(TypeRef t) const {
    switch (kind(t)) {
        case TypeKind::Bool:
        case TypeKind::Char:
        case TypeKind::Int:
        case TypeKind::Long:
        case TypeKind::Double:
        case TypeKind::Short:
        case TypeKind::UChar:
        case TypeKind::UShort:
        case TypeKind::UInt:
        case TypeKind::ULong:
        case TypeKind::Nullptr:
        case TypeKind::Enum:
        case TypeKind::Pointer: return true;
        default: return false;
    }
}

}  // namespace cppi::sema
