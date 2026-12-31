/// @file PendingBodies.cpp
/// @brief Implementation of PendingBodies.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-12-31

#include "sema/PendingBodies.hpp"

#include "sema/AnalysisContext.hpp"

#include <algorithm>
#include <utility>

namespace cppi::sema {

void PendingBodies::use(std::uint32_t function, SourceRange range) {
    if (ctx_.gave_up()) {
        return;
    }
    if (ctx_.sink.muted()) {
        if (ctx_.fn != nullptr && ctx_.fn->trial) {
            trial_uses_[ctx_.fn->function].push_back({function, range});
        }
        return;
    }
    enqueue(function, range);
    if (!binding_) {
        bind_queued(0);
    }
}

void PendingBodies::define(std::uint32_t function) {
    if (ctx_.gave_up() || (!waiting_.contains(function) && !trial_uses_.contains(function))) {
        return;
    }
    const int muted = ctx_.sink.suspend_mute();
    const std::size_t first = queue_.size();
    // Queued already, if the body being bound has just used it: that use says where.
    const auto queued =
        std::find_if(queue_.rbegin(), queue_.rend(), [&](const Use& u) { return u.function == function; });
    enqueue(function, queued != queue_.rend() ? queued->site.range : ctx_.functions[function].range);
    bind_queued(first);
    ctx_.sink.resume_mute(muted);
}

void PendingBodies::enqueue(std::uint32_t function, SourceRange range) {
    if (auto tried = trial_uses_.extract(function)) {
        for (const TrialUse& use : tried.mapped()) {
            enqueue(use.function, use.range);
        }
    }
    if (!waiting_.contains(function)) {
        return;
    }
    Use use;
    use.function = function;
    // Inside the library, the use that matters is the player's.
    use.site = ctx_.library_depth > 0 ? Site{ctx_.library_site, ctx_.library_entry, ctx_.library_user}
                                      : Site{range, {}, ctx_.player_function()};
    use.implicit_site = ctx_.implicit_site;
    use.depth = depth_ + 1;
    queue_.push_back(std::move(use));
}

void PendingBodies::bind_queued(std::size_t first) {
    const bool binding = std::exchange(binding_, true);
    const int depth = depth_;
    const SourceRange implicit_site = ctx_.implicit_site;
    // The first body used goes first, and before the next one, the bodies it uses.
    std::reverse(queue_.begin() + static_cast<std::ptrdiff_t>(first), queue_.end());
    while (queue_.size() > first && !ctx_.gave_up()) {
        const Use use = std::move(queue_.back());
        queue_.pop_back();
        auto bind = waiting_.extract(use.function);
        if (!bind) {
            continue;  // already bound, for another use
        }
        ctx_.implicit_site = use.implicit_site;
        if (use.depth > kMaxDepth) {
            ctx_.give_up(use.site.range, use.site.user, ctx_.functions[use.function].name);
            break;
        }
        const std::size_t used = queue_.size();
        depth_ = use.depth;
        bind.mapped()(use.site);
        std::reverse(queue_.begin() + static_cast<std::ptrdiff_t>(used), queue_.end());
    }
    ctx_.implicit_site = implicit_site;
    depth_ = depth;
    binding_ = binding;
}

}  // namespace cppi::sema
