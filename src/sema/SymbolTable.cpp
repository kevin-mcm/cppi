/// @file SymbolTable.cpp
/// @brief Implementation of SymbolTable.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/SymbolTable.hpp"

#include <algorithm>
#include <utility>

namespace cppi::sema {

Symbol* SymbolTable::find_in(Scope& scope, std::string_view name, int depth) {
    if (Symbol* s = scope.find(name)) {
        return s;
    }
    if (depth >= kMaxUsings) {
        return nullptr;
    }
    Symbol* found = nullptr;
    for (Scope* used : scope.usings()) {
        found = add_up(found, find_in(*used, name, depth + 1));
    }
    return found;
}

Symbol* SymbolTable::add_up(Symbol* first, Symbol* second) {
    if (first == nullptr || second == nullptr || first == second) {
        return first != nullptr ? first : second;
    }
    if (first->kind != SymbolKind::Functions || second->kind != SymbolKind::Functions) {
        return first;
    }
    Symbol both = *first;
    const auto add = [](auto& all, const auto& more) {
        for (const auto& one : more) {
            if (std::ranges::find(all, one) == all.end()) {
                all.push_back(one);
            }
        }
    };
    add(both.functions, second->functions);
    add(both.templates, second->templates);
    if (!second->since || (both.since && *second->since < *both.since)) {
        both.since = second->since;
    }
    added_up_.push_back(std::move(both));
    return &added_up_.back();
}

void SymbolTable::enter_namespace(const std::string& name, SourceRange range) {
    Scope& outer = current();
    Symbol* existing = outer.find(name);
    if (existing == nullptr || existing->kind != SymbolKind::Namespace) {
        namespaces_.emplace_back(Scope::Kind::Namespace);
        Symbol ns;
        ns.kind = SymbolKind::Namespace;
        ns.range = range;
        ns.scope = &namespaces_.back();
        if (existing == nullptr) {
            outer.add(name, ns);
        } else {
            *existing = ns;  // a poisoned name becomes the namespace
        }
        existing = outer.find(name);
    }
    stack_.push_back(existing->scope);
}

std::vector<Scope*> SymbolTable::lasting() {
    std::vector<Scope*> chain = stack_;
    for (Scope*& scope : chain) {
        if (scope->kind() != Scope::Kind::Block && scope->kind() != Scope::Kind::Function) {
            continue;
        }
        Scope* kept = new_class_scope();
        for (const auto& [name, symbol] : scope->symbols()) {
            if (symbol.kind == SymbolKind::Type || symbol.kind == SymbolKind::Template ||
                symbol.kind == SymbolKind::Constant) {
                kept->add(name, symbol);
            } else if (symbol.kind == SymbolKind::Variable && symbol.constant) {  // `const int kSize = 3;`
                Symbol constant = symbol;
                constant.kind = SymbolKind::Constant;
                constant.value = *symbol.constant;
                kept->add(name, constant);
            }
        }
        for (Scope* used : scope->usings()) {
            kept->add_using(used);
        }
        scope = kept;
    }
    return chain;
}

Symbol* SymbolTable::lookup(std::string_view name) {
    Symbol* used = nullptr;
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        if (Symbol* declared = (*it)->find(name)) {
            return used != nullptr ? used : declared;
        }
        used = add_up(used, find_in(**it, name));
        if (used != nullptr && used->kind != SymbolKind::Functions) {
            return used;
        }
    }
    return used;
}

Symbol* SymbolTable::lookup_local(std::string_view name) {
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        const Scope::Kind kind = (*it)->kind();
        if (kind != Scope::Kind::Function && kind != Scope::Kind::Block) {
            break;
        }
        if (Symbol* s = (*it)->find(name)) {
            return s;
        }
    }
    return nullptr;
}

namespace {

/// What `symbol` holds inside: a namespace, or a class with its static members and its types.
Scope* inside(const Symbol* symbol) {
    const bool holds = symbol != nullptr && (symbol->kind == SymbolKind::Namespace || symbol->kind == SymbolKind::Type);
    return holds ? symbol->scope : nullptr;
}

}  // namespace

Scope* SymbolTable::find_inside(Scope* start, std::span<const std::string> scope) {
    for (const std::string& name : scope) {
        if (start == nullptr) {
            return nullptr;
        }
        start = inside(find_in(*start, name));
    }
    return start;
}

Scope* SymbolTable::find_namespace(const std::vector<std::string>& scope) {
    if (scope.empty()) {
        return nullptr;
    }
    Scope* const first = scope.front().empty() ? &global() : inside(lookup(scope.front()));
    return find_inside(first, std::span(scope).subspan(1));
}

Symbol* SymbolTable::lookup_qualified(const std::vector<std::string>& scope, std::string_view name) {
    Scope* const found = find_namespace(scope);
    return found == nullptr ? nullptr : find_in(*found, name);
}

bool SymbolTable::names_function(std::string_view name) {
    const auto names = [&](Scope& scope) {
        const Symbol* const symbol = scope.find(name);
        return scope.hidden().contains(name) ||
               (symbol != nullptr && (symbol->kind == SymbolKind::Functions || symbol->kind == SymbolKind::Template));
    };
    return names(global()) || std::ranges::any_of(namespaces_, names);
}

Symbol* SymbolTable::lookup_inside(Scope& start, std::span<const std::string> scope, std::string_view name) {
    Scope* const found = find_inside(&start, scope);
    return found == nullptr ? nullptr : find_in(*found, name);
}

std::vector<std::string> SymbolTable::visible_names(bool (*filter)(const Symbol&)) const {
    std::vector<std::string> names;
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) {
        for (const auto& [name, symbol] : (*it)->symbols()) {
            if (filter(symbol)) {
                names.push_back(name);
            }
        }
        for (const Scope* used : (*it)->usings()) {
            for (const auto& [name, symbol] : used->symbols()) {
                if (filter(symbol)) {
                    names.push_back(name);
                }
            }
        }
    }
    return names;
}

std::optional<std::string> SymbolTable::qualified_name(std::string_view name, bool (*filter)(const Symbol&)) const {
    // Breadth first, so `a::name` is preferred over `a::b::name`.
    std::vector<std::pair<std::string, const Scope*>> queue{{"", stack_.front()}};
    for (std::size_t i = 0; i < queue.size(); ++i) {
        const auto [prefix, scope] = queue[i];
        if (!prefix.empty()) {
            auto it = scope->symbols().find(name);
            if (it != scope->symbols().end() && filter(it->second)) {
                return prefix + std::string(name);
            }
        }
        for (const auto& [inner, symbol] : scope->symbols()) {
            if (symbol.kind == SymbolKind::Namespace && symbol.scope != nullptr) {
                queue.emplace_back(prefix + inner + "::", symbol.scope);
            }
        }
    }
    return std::nullopt;
}

}  // namespace cppi::sema
