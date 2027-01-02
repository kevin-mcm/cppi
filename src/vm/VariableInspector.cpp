/// @file VariableInspector.cpp
/// @brief Implementation of VariableInspector.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "vm/VariableInspector.hpp"

#include <algorithm>
#include <bit>

#include "support/NumberFormat.hpp"

namespace cppi::detail {

namespace {

bool before_or_at(SourceLocation a, SourceLocation b) {
    return a.line < b.line || (a.line == b.line && a.column <= b.column);
}

bool in_scope(const VariableMeta& v, SourceLocation at) {
    return before_or_at(v.scope.begin, at) && (v.scope.end.line == 0 || before_or_at(at, v.scope.end));
}

constexpr int kMaxDepth = 4;
constexpr std::uint32_t kMaxElements = 64;
constexpr std::uint32_t kMaxLetters = 256;

}  // namespace

std::string VariableInspector::scalar_text(const TypeMeta& type, std::int64_t raw) const {
    switch (type.kind) {
        case ValueKind::Bool: return raw != 0 ? "true" : "false";
        case ValueKind::Char: {
            if (raw >= 32 && raw < 127) {
                return std::string("'") + static_cast<char>(raw) + "' (" + std::to_string(raw) + ")";
            }
            return std::to_string(raw);
        }
        case ValueKind::Double: return NumberFormat::shortest(std::bit_cast<double>(raw));
        case ValueKind::ULong: return std::to_string(static_cast<std::uint64_t>(raw));
        case ValueKind::Enum:
            for (std::size_t i = 0; i < type.enum_values.size(); ++i) {
                if (type.enum_values[i] == raw) {
                    return type.enumerators[i];
                }
            }
            return std::to_string(raw);
        case ValueKind::Pointer:
        case ValueKind::Nullptr: {
            if (raw == 0) {
                return "nullptr";
            }
            const std::uint32_t address = PackedPointer::address(raw);
            if (address >= Memory::kHeapBase) {
                return "heap object";
            }
            if (auto name = describe(address)) {
                return "&" + *name;
            }
            return "dangling pointer";
        }
        default: return std::to_string(raw);
    }
}

Variable VariableInspector::render(std::string name, std::uint32_t address, std::uint32_t type, int depth) const {
    const TypeMeta& t = program_.types[type];
    Variable v;
    v.name = std::move(name);
    v.type = t.name;
    if (t.kind == ValueKind::Array) {
        const std::uint32_t elem_cells = std::max<std::uint32_t>(1, program_.types[t.element].cells);
        std::string summary;
        bool simple = true;
        for (std::uint32_t i = 0; i < t.count && i < kMaxElements && depth < kMaxDepth; ++i) {
            v.children.push_back(render("[" + std::to_string(i) + "]", address + i * elem_cells, t.element, depth + 1));
            simple = simple && v.children.back().children.empty();
            summary += (i > 0 ? ", " : "") + v.children.back().value;
        }
        v.value = simple && t.count <= 8 ? "{" + summary + "}" : "{...}";
        return v;
    }
    if (t.kind == ValueKind::Record && render_container(v, t, address, depth)) {
        return v;
    }
    if (t.kind == ValueKind::Record) {
        std::string summary;
        bool simple = true;
        for (const auto& f : t.fields) {
            if (depth >= kMaxDepth) {
                break;
            }
            v.children.push_back(f.reference ? render_referred(f, address + f.offset, depth + 1)
                                             : render(f.name, address + f.offset, f.type, depth + 1));
            simple = simple && v.children.back().children.empty();
            summary += (summary.empty() ? "" : ", ") + f.name + "=" + v.children.back().value;
        }
        v.value = simple && t.fields.size() <= 6 ? "{" + summary + "}" : "{...}";
        return v;
    }
    if (!memory_.initialized(address)) {
        v.initialized = false;
        v.value = "?";
        return v;
    }
    v.value = scalar_text(t, memory_.value(address));
    return v;
}

Variable VariableInspector::render_referred(const TypeMeta::Field& field, std::uint32_t address, int depth) const {
    const TypeMeta& t = program_.types[field.type];
    const std::uint32_t cells = std::max<std::uint32_t>(1, t.cells);
    if (memory_.initialized(address) && memory_.check(memory_.value(address), cells) == Memory::Fault::None) {
        return render(field.name, PackedPointer::address(memory_.value(address)), field.type, depth);
    }
    Variable v;
    v.name = field.name;
    v.type = t.name;
    v.initialized = memory_.initialized(address);
    v.value = v.initialized ? "dangling reference" : "?";
    return v;
}

std::optional<std::int64_t> VariableInspector::member(const TypeMeta& t, std::uint32_t address,
                                                      std::string_view name) const {
    const auto field = std::ranges::find(t.fields, name, &TypeMeta::Field::name);
    if (field == t.fields.end() || !memory_.initialized(address + field->offset)) {
        return std::nullopt;
    }
    return memory_.value(address + field->offset);
}

std::optional<VariableInspector::Elements> VariableInspector::elements(const TypeMeta& t, std::uint32_t address) const {
    Elements out;
    out.type = t.element;
    const std::uint32_t cells = std::max<std::uint32_t>(1, program_.types[t.element].cells);
    const std::uint32_t most = t.name.starts_with("string") ? kMaxLetters : kMaxElements;
    const auto shown = [&out, most] { return std::min(out.count, most); };
    const auto counted = [&out](std::optional<std::int64_t> size) {
        out.count = static_cast<std::uint32_t>(std::max<std::int64_t>(0, size.value_or(0)));
        return size.has_value();
    };
    if (const auto ring = std::ranges::find(t.fields, "ring_", &TypeMeta::Field::name); ring != t.fields.end()) {
        // Nodes: each one begins with its links, whose first one is the next node, and then comes the element.
        const TypeMeta& links = program_.types[ring->type];
        const std::uint32_t start = address + ring->offset;
        if (!counted(member(links, start, "size"))) {
            return std::nullopt;
        }
        const std::uint32_t head = program_.types[links.fields.front().type].cells;
        std::uint32_t node = start;
        for (std::uint32_t i = 0; i < shown(); ++i) {
            const std::int64_t next = memory_.value(node);
            if (!memory_.initialized(node) || memory_.check(next, head + cells) != Memory::Fault::None) {
                break;  // in the middle of a change
            }
            node = PackedPointer::address(next);
            out.places.push_back(node + head);
        }
        return out;
    }
    if (!counted(member(t, address, "size_"))) {
        return std::nullopt;
    }
    if (const auto blocks = member(t, address, "blocks_")) {  // std::deque: blocks of 16, and a table with them
        const std::int64_t first = member(t, address, "first_").value_or(0);
        const std::int64_t places = std::max<std::int64_t>(1, member(t, address, "table_").value_or(0)) * 16;
        for (std::uint32_t i = 0; i < shown() && *blocks != 0; ++i) {
            const auto at = static_cast<std::uint32_t>((first + i) % places);
            const std::int64_t block = memory_.value(PackedPointer::address(*blocks) + at / 16);
            out.places.push_back(PackedPointer::address(block) + at % 16 * cells);
        }
        return out;
    }
    const auto data = member(t, address, "data_");
    if (!data) {
        return std::nullopt;
    }
    for (std::uint32_t i = 0; i < shown() && *data != 0; ++i) {
        out.places.push_back(PackedPointer::address(*data) + i * cells);
    }
    return out;
}

bool VariableInspector::render_container(Variable& v, const TypeMeta& t, std::uint32_t address, int depth) const {
    if (!t.library) {
        return false;
    }
    // What holds the container that it uses, or its elements in an array.
    for (const std::string_view inside : {"c", "__elems"}) {
        const auto field = std::ranges::find(t.fields, inside, &TypeMeta::Field::name);
        if (field != t.fields.end()) {
            Variable contents = render(std::move(v.name), address + field->offset, field->type, depth);
            contents.type = t.name;
            v = std::move(contents);
            return true;
        }
    }
    if (t.element == 0) {
        return false;
    }
    const std::optional<Elements> found = elements(t, address);
    if (!found) {
        return false;
    }
    const Elements& shown = *found;
    if (t.name == "string" || t.name == "string_view") {
        std::string text;
        for (const std::uint32_t place : shown.places) {
            text += static_cast<char>(memory_.value(place));
        }
        v.value = "\"" + text + (shown.count > shown.places.size() ? "..." : "") + "\"";
        return true;
    }
    const bool keys = t.name.find("map<") < t.name.find('<');  // std::map, std::unordered_multimap...
    std::string summary;
    bool simple = true;
    for (std::uint32_t i = 0; i < shown.places.size() && depth < kMaxDepth; ++i) {
        std::string name = "[" + std::to_string(i) + "]";
        std::uint32_t place = shown.places[i];
        std::uint32_t type = shown.type;
        std::string key;
        if (keys) {  // the value that each key has
            const TypeMeta& pair = program_.types[type];
            key = render("", place, pair.fields[0].type, depth + 1).value;
            name = "[" + key + "]";
            place += pair.fields[1].offset;
            type = pair.fields[1].type;
            key += "=";
        }
        v.children.push_back(render(std::move(name), place, type, depth + 1));
        simple = simple && v.children.back().children.empty();
        summary += (i > 0 ? ", " : "") + key + v.children.back().value;
    }
    if (shown.count == 0) {
        v.value = "{}";
    } else if (!simple) {
        v.value = "{...}";
    } else if (shown.count <= 8) {
        v.value = "{" + summary + "}";
    } else {
        v.value = "{size=" + std::to_string(shown.count) + "}";
    }
    return true;
}

std::optional<std::string> VariableInspector::path_in(std::uint32_t address, std::uint32_t start, std::uint32_t type,
                                                      const std::string& name) const {
    const TypeMeta& t = program_.types[type];
    const std::uint32_t cells = std::max<std::uint32_t>(1, t.cells);
    if (address < start || address >= start + cells) {
        return std::nullopt;
    }
    if (address == start && t.kind != ValueKind::Array && t.kind != ValueKind::Record) {
        return name;
    }
    if (t.kind == ValueKind::Array) {
        const std::uint32_t elem = std::max<std::uint32_t>(1, program_.types[t.element].cells);
        const std::uint32_t i = (address - start) / elem;
        return path_in(address, start + i * elem, t.element, name + "[" + std::to_string(i) + "]");
    }
    if (t.kind == ValueKind::Record && !t.library) {
        for (const auto& f : t.fields) {
            if (f.reference) {
                continue;  // what it refers to has its own name
            }
            if (auto p = path_in(address, start + f.offset, f.type, name + "." + f.name)) {
                return p;
            }
        }
    }
    return name;
}

std::optional<std::string> VariableInspector::describe(std::uint32_t address) const {
    for (const auto& frame : frames_) {
        for (const auto& v : program_.functions[frame.function].locals) {
            if (v.reference) {
                continue;
            }
            if (auto p = path_in(address, frame.base + v.offset, v.type, v.name)) {
                return p;
            }
        }
    }
    for (const auto& v : program_.globals) {
        if (auto p = path_in(address, Memory::kStackBase + v.offset, v.type, v.name)) {
            return p;
        }
    }
    return std::nullopt;
}

std::vector<StackFrame> VariableInspector::call_stack() const {
    std::vector<StackFrame> out;
    for (const auto& frame : frames_) {
        const FunctionMeta& fn = program_.functions[frame.function];
        StackFrame sf;
        sf.function = fn.name;
        sf.location = frame.location;
        for (const auto& v : fn.locals) {
            if (!in_scope(v, frame.location.begin)) {
                continue;
            }
            std::uint32_t address = frame.base + v.offset;
            if (v.reference) {
                if (!memory_.initialized(address)) {
                    continue;  // not bound yet
                }
                address = PackedPointer::address(memory_.value(address));
            }
            sf.locals.push_back(render(v.name, address, v.type, 0));
        }
        out.push_back(std::move(sf));
    }
    return out;
}

std::vector<Variable> VariableInspector::globals() const {
    std::vector<Variable> out;
    out.reserve(program_.globals.size());
    for (const auto& v : program_.globals) {
        if (!v.library) {
            out.push_back(render(v.name, Memory::kStackBase + v.offset, v.type, 0));
        }
    }
    return out;
}

}  // namespace cppi::detail
