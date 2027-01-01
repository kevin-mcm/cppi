#pragma once

/// @file StatementBinder.hpp
/// @brief Binds statements: control flow, block scopes, local declarations, and
/// the destruction of local objects when their scope ends.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/AnalysisContext.hpp"
#include "sema/BoundTree.hpp"

#include "ast/Stmt.hpp"

#include <vector>

namespace cppi::sema {

/// Binds statements.
class StatementBinder {
public:
    /// @param ctx The shared analysis state.
    explicit StatementBinder(AnalysisContext& ctx) noexcept : ctx_(ctx) {}

    /// Binds `stmt` (after checking its language features) and appends the
    /// result to `out`. May redirect later statements of the same block into a
    /// nested block, so `out` is passed by pointer and can change.
    void bind(const ast::Stmt& stmt, std::vector<BStmt>*& out);

    /// A `{ ... }` with its own scope.
    [[nodiscard]] BBlock bind_block(const ast::Block& block, SourceRange range);
    /// The statements of a block in the current scope (function bodies).
    void bind_statements(const std::vector<ast::Stmt>& statements, std::vector<BStmt>& out);

    /// Destroys the temporaries created since `mark` (newest first) and
    /// forgets them.
    [[nodiscard]] std::vector<BStmt> release_temporaries(std::size_t mark) const;
    /// Forgets the temporaries created since `mark` (their code never runs).
    void drop_temporaries(std::size_t mark) const;

    /// Whether control can never reach the end of `stmt`.
    [[nodiscard]] static bool always_returns(const BStmt& stmt);

private:
    /// A bound statement holding `node`.
    static BStmt wrap(SourceRange range, auto node) {
        BStmt s;
        s.range = range;
        s.node.emplace<decltype(node)>(std::move(node));  // an assignment would build another variant first
        return s;
    }
    /// A sub-statement (if/loop body) in its own scope.
    BStmtPtr bind_substatement(const ast::Stmt* stmt, SourceRange range);
    /// An expression statement (destroying its temporaries).
    void bind_expression(const ast::ExprStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// The prelude's in-place operations on raw storage (std::vector):
    /// `__cppi_construct(p, value)` copies `value` into `*p`,
    /// `__cppi_construct_moved(p, value)` moves it (or copies, without a move
    /// constructor), and `__cppi_destroy(p)` runs `~T()` and leaves `*p`
    /// uninitialized. True if `call` was one of them.
    bool bind_in_place(const ast::CallExpr& call, SourceRange range, std::vector<BStmt>& out);
    /// The range of `for (x : {1, 2, 3})`: a temporary std::initializer_list.
    BExprPtr braced_range(const ast::InitList& list, SourceRange range);
    /// Condition with an optional declaration; declarations go into `pre`.
    std::optional<BExpr> bind_condition(const ast::Condition& c, std::vector<BStmt>& pre);
    // A template that returns `auto` is bound while its caller is (Nesting), so
    // what these steps need after the statements inside is kept in functions of
    // its own, off the stack meanwhile.

    /// What does not nest in a function: jumps, and what declares something other than a variable.
    void bind_other(const ast::Stmt& stmt, std::vector<BStmt>*& out);
    /// False, after reporting E0231, if `what` is not declared at namespace scope.
    [[nodiscard]] bool at_top_level(SourceRange range, const char* what) const;
    /// Reports that `what` cannot be declared here.
    void reject(SourceRange range, const char* what) const;
    /// A `{ ... }` inside another block.
    void bind_nested_block(const ast::Block& block, SourceRange range, std::vector<BStmt>& out);
    /// `break` or `continue`.
    void bind_jump(bool is_break, SourceRange range, std::vector<BStmt>& out) const;
    /// `if` / `if constexpr`.
    void bind_if(const ast::IfStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// Adds a bound `if` to `out`, in the block of what its condition declares (`outer`).
    static void add_if(BIf node, BBlock outer, SourceRange range, std::vector<BStmt>& out);
    /// `while`.
    void bind_while(const ast::WhileStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// `do ... while`.
    void bind_do(const ast::DoWhileStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// `for`.
    void bind_for(const ast::ForStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// Range-based `for` over an array or a class.
    void bind_range_for(const ast::RangeForStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// Range-based `for` over a class, through its begin() and end().
    void bind_range_for_class(const ast::RangeForStmt& s, BExprPtr container, SourceRange range,
                              std::vector<BStmt>& out);
    /// The same when they give objects with `!=`, `++` and `*`. `outer` has what goes before the loop.
    void bind_range_for_iterators(const ast::RangeForStmt& s, BExprPtr begin, BExprPtr end, SourceRange range,
                                  BBlock outer, std::vector<BStmt>& out);
    /// `return`.
    void bind_return(const ast::ReturnStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// The first `return` of a lambda without `-> T` or an `auto` function: it decides the type.
    void bind_first_return(const ast::ReturnStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// The type that `decl`, which returns `auto&`, `auto*` or `decltype(auto)`, gets from `return value;`.
    [[nodiscard]] std::optional<TypeRef> deduced_return(const ast::FunctionDecl& decl, const ast::Expr& value);
    /// Adds the evaluation of `value` to `out`.
    static void add_expression(BExprPtr value, SourceRange range, std::vector<BStmt>& out);
    /// Where the function being bound builds the record it returns.
    [[nodiscard]] BExprPtr result_object(SourceRange range) const;
    /// Returns the record `value`, built where the caller asked for it.
    void return_record(BExprPtr value, std::size_t mark, SourceRange range, std::vector<BStmt>& out);
    /// Adds the return of `value` (null: none) to `out`; temporaries from `mark` on are destroyed.
    void add_return(BExprPtr value, std::size_t mark, SourceRange range, std::vector<BStmt>& out) const;
    /// `switch`.
    void bind_switch(const ast::SwitchStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// `static_assert`: evaluated now.
    void bind_static_assert(const ast::StaticAssert& s, SourceRange range);
    /// `throw` / `throw;`.
    void bind_throw(const ast::ThrowStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// `try` and its catch clauses.
    void bind_try(const ast::TryStmt& s, SourceRange range, std::vector<BStmt>& out);
    /// The block that handles one catch clause of table `table`.
    std::optional<BStmt> bind_catch(const ast::CatchClause& clause, std::uint32_t table);

    /// The shared analysis state.
    AnalysisContext& ctx_;
};

}  // namespace cppi::sema
