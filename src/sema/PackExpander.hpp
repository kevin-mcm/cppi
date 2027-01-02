#pragma once

/// @file PackExpander.hpp
/// @brief Repeats what a variadic template does with its packs, in the copy of it that an instance has.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "ast/Stmt.hpp"
#include "sema/AnalysisContext.hpp"

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace cppi::sema {

/// Rewrites a copy of a template's declaration for packs whose sizes are known: `f(args...)` with two
/// elements becomes `f(args[0], args[1])`, and `(args + ...)`, `args[0] + args[1]`. What is left has no
/// packs, except those of the templates inside it, whose own instances are still to be made.
class PackExpander {
public:
    /// How many elements each pack has, by name.
    using Sizes = std::map<std::string, std::size_t, std::less<>>;

    /// @param ctx The shared analysis state.
    /// @param sizes The packs of the template.
    PackExpander(AnalysisContext& ctx, const Sizes& sizes) : ctx_(ctx), packs_(sizes.begin(), sizes.end()) {}

    /// The name of element `index` of the pack `name`.
    [[nodiscard]] static std::string element(std::string_view name, std::size_t index);

    /// The function that the template declares, or the call operator of a generic lambda.
    void expand(ast::FunctionDecl& function);
    /// The class that the template declares.
    void expand(ast::RecordDef& record) { visit(record); }
    /// What the template declares, or the definition of a member outside its class.
    void expand(ast::Stmt& stmt) { visit(stmt); }
    /// The variable that the template declares.
    void expand(ast::DeclStmt& decl) { visit(decl); }
    /// A type.
    void expand(ast::TypeDesc& desc) { visit(desc); }
    /// The arguments of a template.
    void expand(std::vector<ast::TypeDesc>& list) { visit(list); }
    /// The name of a class or a concept, with its arguments.
    void expand(ast::TypeSpec& spec) { visit(spec); }
    /// A constraint.
    void expand(ast::Expr& expr) { visit(expr); }

private:
    /// What to do with `pattern...`.
    struct Times {
        bool keep = false;      ///< leave it as it is: its packs are those of a template inside this one
        std::size_t count = 0;  ///< how many times to repeat the pattern
    };
    /// How many elements the packs in `names` have.
    [[nodiscard]] Times times(const std::vector<std::string>& names, SourceRange range);
    /// Is one of `names` a pack?
    [[nodiscard]] bool names_pack(const std::vector<std::string>& names) const;
    /// Puts in `items` every repetition of those that are patterns: `names_of(item)` gives what a pattern
    /// names, or null, and `strip(item)` what is repeated.
    template <class Item, class Names, class Strip>
    void repeat(std::vector<Item>& items, Names names_of, Strip strip);

    /// A name that may be one of a pack: then it is the one of the element being written.
    void rename(std::string& name, SourceRange range);
    /// The names before a `::`.
    void rename_scope(std::vector<std::string>& scope, std::shared_ptr<ast::TypeSpec>& scope_class, SourceRange range);
    /// `name` is something else until the end of the block.
    void hide(const std::string& name) { packs_.erase(name); }

    void visit(ast::TypeSpec& spec);
    void visit(ast::Declarator& declarator, SourceRange range);
    void visit(ast::TypeDesc& desc);
    void visit(std::vector<ast::TypeDesc>& list);
    void visit(ast::Expr& expr);
    void visit(std::vector<ast::Expr>& list);
    void visit(ast::LambdaExpr& lambda);
    void visit(ast::RequiresExpr& expr);
    void visit(ast::Stmt& stmt);
    void visit(ast::DeclStmt& decl);
    void visit(ast::VarDeclarator& var);
    void visit(ast::MemberInit& init);
    void visit(ast::BaseSpec& base) { visit(base.type); }
    void visit(ast::MemberUsing& declared) { rename_scope(declared.scope, declared.scope_class, declared.range); }
    void visit(ast::Condition& condition);
    void visit(ast::FunctionDecl& function, bool own_autos = false);
    void visit(std::vector<ast::Param>& params, bool own_autos);
    void visit(ast::RecordDef& record);
    void visit(ast::TemplateDecl& decl);
    void visit(std::vector<ast::TemplateParam>& params);
    /// What an owning pointer holds, if it holds something.
    template <class Node>
    void visit(ast::NodePtr<Node>& node);
    /// A copy of what a shared pointer holds: the original belongs to the template.
    template <class Node>
    void visit(std::shared_ptr<Node>& node);
    /// `(args + ...)` written out.
    [[nodiscard]] ast::Expr fold(ast::FoldExpr& expr, SourceRange range);

    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// The packs and how many elements they have: none yet, for those of a template inside this one.
    std::map<std::string, std::optional<std::size_t>, std::less<>> packs_;
    /// Those that are parameters or captures of a function: objects, not types.
    std::set<std::string, std::less<>> objects_;
    /// The element being written, inside a pattern.
    std::optional<std::size_t> element_;
};

}  // namespace cppi::sema
