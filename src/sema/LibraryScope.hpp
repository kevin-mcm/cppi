#pragma once

/// @file LibraryScope.hpp
/// @brief RAII: while alive, the analyzer is binding standard library code
/// (features are not gated, diagnostics point at the player's call site).
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "sema/AnalysisContext.hpp"

#include <cppi/SourceRange.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace cppi::sema {

/// RAII guard marking that the standard library is being bound.
class LibraryScope {
public:
    /// `entry`: the library template instance being bound, named for notes ("std::sort<P>").
    /// `user`: the player's function that uses it, if it is not the one being bound now.
    LibraryScope(AnalysisContext& ctx, SourceRange site, std::string entry = {},
                 std::optional<std::uint32_t> user = std::nullopt)
        : ctx_(ctx),
          previous_site_(ctx.library_site),
          previous_entry_(ctx.library_entry),
          previous_user_(ctx.library_user) {
        if (ctx_.library_depth == 0) {
            // Used from an implicit member function, which has no lines of its own.
            ctx_.library_site = site.begin.line != 0 ? site : ctx_.implicit_site;
            ctx_.library_entry = std::move(entry);
            ctx_.library_user = user ? *user : ctx_.player_function();
        }
        ++ctx_.library_depth;
        ctx_.features.suspend(true);
    }
    LibraryScope(const LibraryScope&) = delete;
    LibraryScope& operator=(const LibraryScope&) = delete;
    LibraryScope(LibraryScope&&) = delete;
    LibraryScope& operator=(LibraryScope&&) = delete;
    /// Restores the previous site and feature gating.
    ~LibraryScope() {
        --ctx_.library_depth;
        ctx_.library_site = previous_site_;
        ctx_.library_entry = std::move(previous_entry_);
        ctx_.library_user = previous_user_;
        ctx_.features.suspend(ctx_.library_depth > 0);
    }

private:
    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// Site to restore.
    SourceRange previous_site_;
    /// Entry to restore.
    std::string previous_entry_;
    /// User to restore.
    std::uint32_t previous_user_;
};

}  // namespace cppi::sema
