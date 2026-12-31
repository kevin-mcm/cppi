#pragma once

/// @file Nesting.hpp
/// @brief RAII: while alive, a construct is being bound inside others.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-12-31

#include "sema/AnalysisContext.hpp"

namespace cppi::sema {

/// Counts what is being bound inside something else (AnalysisContext::nesting),
/// a measure of the machine stack in use that is the same on every platform.
class Nesting {
public:
    /// `weight`: 1 for a statement or an expression, less than 1 KB of stack in a Release build.
    explicit Nesting(AnalysisContext& ctx, int weight = 1) noexcept : ctx_(ctx), weight_(weight) {
        ctx_.nesting += weight_;
    }
    Nesting(const Nesting&) = delete;
    Nesting& operator=(const Nesting&) = delete;
    Nesting(Nesting&&) = delete;
    Nesting& operator=(Nesting&&) = delete;
    /// Goes back to what was being bound outside.
    ~Nesting() { ctx_.nesting -= weight_; }

    /// What fits in the stack of a small thread or a browser (about 1 MB) with
    /// room to spare: templates that need more are given up on. It is enough for
    /// `template <int N> auto sum()` to add the numbers from 1 to 100.
    static constexpr int kMax = 850;

private:
    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// What this construct adds.
    int weight_;
};

}  // namespace cppi::sema
