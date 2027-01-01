#pragma once

/// @file TemplateMatcher.hpp
/// @brief Finds what the parameters of a template stand for, from what it is used with.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "ast/Stmt.hpp"
#include "sema/AnalysisContext.hpp"
#include "sema/TemplateInfo.hpp"

#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace cppi::sema {

/// Compares types as a template writes them (`const std::vector<T>&`, `T (&)[N]`) with actual ones, and
/// keeps what each parameter has to be ([temp.deduct]). What does not say it, like `typename T::type`,
/// is not looked at: whoever asks checks that the whole fits.
class TemplateMatcher {
public:
    /// Template parameter -> its argument (a pack_of() for a pack).
    using Bindings = std::map<std::string, TypeRef, std::less<>>;
    /// A type, and whether what has it is const.
    struct Qualified {
        TypeRef type = 0;       ///< the type
        bool is_const = false;  ///< is it const?
    };

    /// @param ctx The shared analysis state.
    /// @param t The template whose parameters are looked for.
    TemplateMatcher(AnalysisContext& ctx, const TemplateInfo& t) noexcept : ctx_(ctx), t_(t) {}

    /// The arguments that are written: `convert<int>(2.5)`. False if they are too many.
    [[nodiscard]] bool give(const std::vector<TypeRef>& written);
    /// Those of a call: an argument has to convert to its parameter.
    [[nodiscard]] bool call(const std::vector<ast::Param>& params, const std::vector<const BExpr*>& args);
    /// The arguments of an instance, for those of a specialization: they have to be the same.
    [[nodiscard]] bool instance(const std::vector<ast::TypeDesc>& pattern, const std::vector<TypeRef>& args);
    /// The types of a function, for a declaration that specializes `decl`: they have to be the same.
    [[nodiscard]] bool signature(const ast::FunctionDecl& decl, const std::vector<TypeRef>& types, TypeRef result);
    /// The parameters of another function template, to know which one is for less: see
    /// TemplateEngine::more_specialized(). Those from `pack` on are elements of its pack.
    [[nodiscard]] bool parameters(const std::vector<ast::Param>& params, const std::vector<TypeRef>& types,
                                  std::size_t pack);

    /// What was found.
    [[nodiscard]] const Bindings& bindings() const noexcept { return bindings_; }

private:
    /// How close the types have to be.
    enum class Mode : std::uint8_t {
        Call,   ///< what the argument of a call can become without a conversion of its class
        Exact,  ///< the same
    };
    using Parts = std::span<const ast::DeclaratorPart>;

    /// Is `spec` just the name of a parameter?
    [[nodiscard]] bool is_parameter(const ast::TypeSpec& spec) const;
    /// Is the parameter `name` a pack?
    [[nodiscard]] bool is_pack(const std::string& name) const;
    /// `name` is `type`. False if it was something else.
    [[nodiscard]] bool bind(const std::string& name, TypeRef type);
    /// Matches `count` elements with a pattern that names packs: `match_one(i)` does it for one.
    template <class F>
    [[nodiscard]] bool elements(const std::vector<std::string>& names, std::size_t count, F match_one);
    /// One argument of a call.
    [[nodiscard]] bool argument(const ast::TypeSpec& spec, const ast::Declarator& declarator, const BExpr& arg);
    /// `{1, 2, 3}`, for a std::initializer_list<T>.
    [[nodiscard]] bool braced(const ast::TypeSpec& spec, const ast::InitList& list);
    /// A type: `parts` are the `*`, `&`... after its name.
    [[nodiscard]] bool match(const ast::TypeSpec& spec, Parts parts, Qualified actual, Mode mode);
    /// The name of a type, with its arguments.
    [[nodiscard]] bool match(const ast::TypeSpec& spec, Qualified actual, Mode mode);
    /// `Box<T>` with an instance of Box, or with a class that inherits from one.
    [[nodiscard]] bool match_class(const ast::TypeSpec& spec, TypeRef actual, Mode mode);
    /// `Grid<T>`, the name that the template `alias` gives to another type.
    [[nodiscard]] bool match_alias(const TemplateInfo& alias, const ast::TypeSpec& spec, Qualified actual, Mode mode);
    /// Arguments of templates, or the parameters of a function type: the last `optional` may be left out.
    [[nodiscard]] bool list(const std::vector<ast::TypeDesc>& patterns, const std::vector<TypeRef>& actual,
                            std::size_t optional);
    /// One of them.
    [[nodiscard]] bool one(const ast::TypeDesc& pattern, TypeRef actual);
    /// Is `spec`, which names no parameter, the type `actual`?
    [[nodiscard]] bool is_type(const ast::TypeSpec& spec, TypeRef actual);
    /// What `spec` names where the template was declared.
    [[nodiscard]] const Symbol* find(const ast::TypeSpec& spec) const;
    /// Arguments one after another, without packs.
    [[nodiscard]] std::vector<TypeRef> flat(const std::vector<TypeRef>& args) const;

    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// The template.
    const TemplateInfo& t_;
    /// See bindings().
    Bindings bindings_;
    /// The parameters whose argument is written: what is passed just converts to it.
    std::set<std::string, std::less<>> given_;
};

}  // namespace cppi::sema
