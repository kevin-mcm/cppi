/// @file NodeFeatureMap.cpp
/// @brief Implementation of NodeFeatureMap.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "parse/NodeFeatureMap.hpp"

#include "parse/TreeSitterUtils.hpp"

#include <algorithm>
#include <iterator>

namespace cppi::parse {

namespace {

struct Entry {
    std::string_view kind;
    Feature feature;
};

// Node kinds from tree-sitter-cpp's grammar. Kinds not listed here are
// neutral (they don't introduce a feature by themselves).
constexpr Entry kTable[] = {
    {"call_expression", Feature::FunctionCalls},

    {"init_declarator", Feature::Variables},
    {"assignment_expression", Feature::Variables},

    {"binary_expression", Feature::Operators},
    {"unary_expression", Feature::Operators},
    {"update_expression", Feature::Operators},
    {"comma_expression", Feature::Operators},
    {"sizeof_expression", Feature::Operators},
    {"cast_expression", Feature::Operators},

    {"switch_statement", Feature::Conditionals},
    {"case_statement", Feature::Conditionals},
    {"conditional_expression", Feature::Conditionals},

    {"while_statement", Feature::Loops},
    {"do_statement", Feature::Loops},
    {"for_statement", Feature::Loops},
    {"break_statement", Feature::Loops},
    {"continue_statement", Feature::Loops},

    {"compound_statement", Feature::Blocks},

    {"function_definition", Feature::UserFunctions},
    {"return_statement", Feature::UserFunctions},

    {"subscript_expression", Feature::Arrays},
    {"array_declarator", Feature::Arrays},
    {"initializer_list", Feature::Arrays},

    {"string_literal", Feature::Strings},
    {"raw_string_literal", Feature::RawStrings},
    {"concatenated_string", Feature::Strings},
    {"char_literal", Feature::Strings},

    {"struct_specifier", Feature::Structs},
    {"union_specifier", Feature::Unions},
    {"field_expression", Feature::Structs},

    {"class_specifier", Feature::Classes},
    {"access_specifier", Feature::Classes},
    {"friend_declaration", Feature::Friends},
    {"this", Feature::Classes},

    {"base_class_clause", Feature::Inheritance},
    {"virtual", Feature::Inheritance},

    {"pointer_declarator", Feature::Pointers},
    {"abstract_pointer_declarator", Feature::Pointers},
    {"pointer_expression", Feature::Pointers},
    {"new_expression", Feature::Pointers},
    {"delete_expression", Feature::Pointers},

    {"reference_declarator", Feature::References},
    {"abstract_reference_declarator", Feature::References},

    {"template_type", Feature::Templates},
    {"template_method", Feature::Templates},

    {"namespace_definition", Feature::Namespaces},
    {"namespace_alias_definition", Feature::Namespaces},

    {"try_statement", Feature::Exceptions},
    {"throw_statement", Feature::Exceptions},
    {"catch_clause", Feature::Exceptions},

    {"preproc_include", Feature::Preprocessor},
    {"preproc_def", Feature::Preprocessor},
    {"preproc_function_def", Feature::Preprocessor},
    {"preproc_ifdef", Feature::Preprocessor},
    {"preproc_if", Feature::Preprocessor},
    {"preproc_call", Feature::Preprocessor},

    {"for_range_loop", Feature::RangeFor},
    {"lambda_expression", Feature::Lambdas},
    {"nullptr", Feature::Nullptr},
    {"static_assert_declaration", Feature::StaticAssert},
    {"alias_declaration", Feature::TypeAliases},
    {"user_defined_literal", Feature::UserDefinedLiterals},
    {"decltype", Feature::Decltype},
    {"attribute_declaration", Feature::Attributes},
    {"variadic_type_parameter_declaration", Feature::VariadicTemplates},
    {"variadic_parameter_declaration", Feature::VariadicTemplates},
    {"parameter_pack_expansion", Feature::VariadicTemplates},
    {"fold_expression", Feature::FoldExpressions},
    {"init_statement", Feature::IfInitializers},

    {"structured_binding_declarator", Feature::StructuredBindings},

    {"concept_definition", Feature::Concepts},
    {"requires_clause", Feature::Concepts},
    {"requires_expression", Feature::Concepts},

    {"co_await_expression", Feature::Coroutines},
    {"co_return_statement", Feature::Coroutines},
    {"co_yield_statement", Feature::Coroutines},

    {"module_declaration", Feature::Modules},
    {"import_declaration", Feature::Modules},
};

bool has_child_of_kind(TSNode node, std::string_view kind) noexcept {
    const std::uint32_t count = ts_node_child_count(node);
    for (std::uint32_t i = 0; i < count; ++i) {
        if (kind_of(ts_node_child(node, i)) == kind) {
            return true;
        }
    }
    return false;
}

/// The child of `node` in a field of the grammar; null if it has none.
TSNode field_of(TSNode node, std::string_view name) noexcept {
    return ts_node_child_by_field_name(node, name.data(), static_cast<std::uint32_t>(name.size()));
}

/// `template <> ...`, `template <class T> struct Box<T*> ...`, `template <class T> T pi = ...`.
Feature template_feature(TSNode node) noexcept {
    const TSNode params = field_of(node, "parameters");
    if (!ts_node_is_null(params) && ts_node_named_child_count(params) == 0) {
        return Feature::TemplateSpecialization;
    }
    const std::uint32_t count = ts_node_named_child_count(node);
    const TSNode inner = count > 0 ? ts_node_named_child(node, count - 1) : TSNode{};
    if (ts_node_is_null(inner)) {
        return Feature::Templates;
    }
    const std::string_view kind = kind_of(inner);
    if (kind == "struct_specifier" || kind == "class_specifier") {
        const TSNode name = field_of(inner, "name");
        return !ts_node_is_null(name) && kind_of(name) == "template_type" ? Feature::TemplateSpecialization
                                                                          : Feature::Templates;
    }
    if (kind == "declaration") {
        TSNode declarator = field_of(inner, "declarator");
        // Down to the name, also in `const char* name_of = "other";`.
        for (std::string_view outer = ts_node_is_null(declarator) ? "" : kind_of(declarator);
             outer == "init_declarator" || outer == "pointer_declarator" || outer == "array_declarator";
             outer = ts_node_is_null(declarator) ? "" : kind_of(declarator)) {
            declarator = field_of(declarator, "declarator");
        }
        if (!ts_node_is_null(declarator) &&
            (kind_of(declarator) == "identifier" || kind_of(declarator) == "template_function")) {
            return Feature::VariableTemplates;  // `int Box<T>::count = 0;` is a static member
        }
    }
    return Feature::Templates;
}

bool is_floating_literal(std::string_view text) noexcept {
    const bool hex = text.size() > 1 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X');
    if (hex) {
        return text.find_first_of(".pP") != std::string_view::npos;
    }
    return text.find_first_of(".eE") != std::string_view::npos;
}

}  // namespace

std::optional<Feature> NodeFeatureMap::number_literal_feature(std::string_view text) noexcept {
    if (is_floating_literal(text)) {
        return Feature::FloatingPoint;
    }
    if (text.find('\'') != std::string_view::npos) {
        return Feature::DigitSeparators;
    }
    if (text.size() > 1 && text[0] == '0' && (text[1] == 'b' || text[1] == 'B')) {
        return Feature::BinaryLiterals;
    }
    return std::nullopt;
}

std::optional<Feature> NodeFeatureMap::feature_of(TSNode node, std::string_view source) noexcept {
    const std::string_view kind = kind_of(node);

    // Kinds whose feature depends on their contents.
    if (kind == "if_statement") {
        return has_child_of_kind(node, "constexpr") ? Feature::IfConstexpr : Feature::Conditionals;
    }
    if (kind == "operator_name") {  // `operator""_km`
        const bool literal = text_of(node, source).find('"') != std::string_view::npos;
        return literal ? std::optional<Feature>(Feature::UserDefinedLiterals) : std::nullopt;
    }
    if (kind == "enum_specifier") {  // `enum Color : char` came with enum class
        const bool modern = has_child_of_kind(node, "class") || has_child_of_kind(node, "struct") ||
                            !ts_node_is_null(field_of(node, "base"));
        return modern ? Feature::EnumClass : Feature::Enums;
    }
    if (kind == "type_qualifier") {
        const auto text = text_of(node, source);
        if (text == "constexpr" || text == "consteval") {
            return Feature::Constexpr;
        }
        return text == "constinit" ? std::optional<Feature>(Feature::Constinit) : std::nullopt;
    }
    if (kind == "template_declaration") {
        return template_feature(node);
    }
    const auto inside = [&](std::string_view around, Feature feature) {
        const TSNode parent = ts_node_parent(node);
        return !ts_node_is_null(parent) && kind_of(parent) == around ? std::optional<Feature>(feature) : std::nullopt;
    };
    if (kind == "using_declaration") {
        if (has_child_of_kind(node, "enum")) {
            return Feature::UsingEnum;
        }
        return inside("field_declaration_list", Feature::Inheritance).value_or(Feature::Namespaces);
    }
    if (kind == "trailing_return_type") {  // a lambda's is part of it
        return inside("function_declarator", Feature::TrailingReturnTypes);
    }
    if (kind == "nested_namespace_specifier") {  // not in `namespace fa = farm::animals;`
        return inside("namespace_definition", Feature::NestedNamespaces);
    }
    if (kind == "template_parameter_list") {
        return inside("lambda_expression", Feature::TemplateLambdas);
    }
    if (kind == "number_literal") {
        return number_literal_feature(text_of(node, source));
    }
    if (kind == "placeholder_type_specifier") {
        if (has_child_of_kind(node, "decltype")) {  // `decltype(auto)`: the word inside says it
            return std::nullopt;
        }
        // `void f(auto x)`: an abbreviated function template (C++20); `auto x = 1;` is C++11.
        const TSNode param = ts_node_parent(node);
        const TSNode list = ts_node_is_null(param) ? param : ts_node_parent(param);
        const TSNode declarator = ts_node_is_null(list) ? list : ts_node_parent(list);
        if (!ts_node_is_null(declarator) && kind_of(param) == "parameter_declaration" &&
            kind_of(declarator) == "function_declarator") {
            return Feature::Concepts;
        }
        // `auto area() -> double`: the type is written, only after the parameters.
        const TSNode function = ts_node_is_null(param) ? param : field_of(param, "declarator");
        if (!ts_node_is_null(function) && kind_of(function) == "function_declarator" &&
            has_child_of_kind(function, "trailing_return_type")) {
            return std::nullopt;
        }
        return Feature::Auto;
    }
    // `template <Number T>` (a concept, C++20) and `template <int N>` (a non-type
    // parameter, C++98) look the same here: analysis checks the concept's standard.
    if (kind == "null") {  // newer grammars: `nullptr` and `NULL` share one node kind
        return text_of(node, source) == "nullptr" ? std::optional<Feature>(Feature::Nullptr) : std::nullopt;
    }
    if (kind == "declaration") {
        // A prototype declares a function, not a variable.
        const TSNode declarator = ts_node_child_by_field_name(node, "declarator", 10);
        if (!ts_node_is_null(declarator) && kind_of(declarator) == "function_declarator") {
            return Feature::UserFunctions;
        }
        return Feature::Variables;
    }
    if (kind == "primitive_type") {
        const auto text = text_of(node, source);
        if (text == "double" || text == "float") {
            return Feature::FloatingPoint;
        }
        if (text == "char") {
            return Feature::Strings;
        }
        return std::nullopt;
    }
    if (kind == "template_function") {
        // static_cast<int>(x) is a cast, not a template.
        const TSNode name = ts_node_child_by_field_name(node, "name", 4);
        const auto spelling = ts_node_is_null(name) ? std::string_view{} : text_of(name, source);
        if (spelling == "dynamic_cast") {
            return Feature::DynamicCast;
        }
        if (spelling == "static_cast" || spelling == "const_cast" || spelling == "reinterpret_cast") {
            return Feature::Operators;
        }
        return Feature::Templates;
    }

    const auto* it =
        std::find_if(std::begin(kTable), std::end(kTable), [kind](const Entry& e) { return e.kind == kind; });
    if (it == std::end(kTable)) {
        return std::nullopt;
    }
    return it->feature;
}

}  // namespace cppi::parse
