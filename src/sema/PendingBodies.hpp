#pragma once

/// @file PendingBodies.hpp
/// @brief Function bodies that are bound on their first use ([temp.inst]).
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-12-31

#include <cppi/SourceRange.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace cppi::sema {

class AnalysisContext;

/// The bodies nothing has used yet: instances of function templates, members
/// of class template instances, implicit copies and moves. A body that uses
/// others does not wait for them to be bound: they are queued, so a long chain
/// of templates does not nest on the machine stack.
class PendingBodies {
public:
    /// The code that uses a body.
    struct Site {
        SourceRange range;          ///< where the player's code uses it
        std::string library_entry;  ///< the library function that code called, if the use is inside the library
        std::uint32_t user = 0;     ///< the player's function that code is in (0: the script)
    };
    /// Binds one body.
    using Bind = std::function<void(const Site&)>;

    /// @param ctx The shared analysis state (must outlive this object).
    explicit PendingBodies(AnalysisContext& ctx) noexcept : ctx_(ctx) {}

    /// The body of `function` will be bound by `bind`, on its first use.
    void defer(std::uint32_t function, Bind bind) { waiting_.insert_or_assign(function, std::move(bind)); }
    /// The body of `function` is another one: that which waits is not for it.
    void drop(std::uint32_t function) { waiting_.erase(function); }
    /// `function` is used at `range`: its body is bound, if it waits, once the
    /// body being bound is over. A trial (a concept check) uses nothing.
    void use(std::uint32_t function, SourceRange range);
    /// Binds the body of `function` and of all it uses now, even during a
    /// trial: a constant expression calls it.
    void define(std::uint32_t function);

    /// Bodies that use one another, each needing the next, before giving up
    /// (the C++ standard suggests 1024 nested instantiations, [implimits]).
    static constexpr int kMaxDepth = 1024;

private:
    /// A use, until its body is bound.
    struct Use {
        std::uint32_t function = 0;  ///< what is used
        Site site;                   ///< where
        SourceRange implicit_site;   ///< see AnalysisContext::implicit_site
        int depth = 0;               ///< bodies that needed one another up to this one
    };
    /// What a body bound during a trial uses: nothing until something uses that body.
    struct TrialUse {
        std::uint32_t function = 0;  ///< what is used
        SourceRange range;           ///< where
    };
    /// Queues the use of a body that waits.
    void enqueue(std::uint32_t function, SourceRange range);
    /// Binds the queued bodies from position `first` on, and those they use.
    void bind_queued(std::size_t first);

    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// Function -> how to bind its body.
    std::map<std::uint32_t, Bind> waiting_;
    /// Function whose body was bound during a trial -> what it uses.
    std::map<std::uint32_t, std::vector<TrialUse>> trial_uses_;
    /// Uses whose body is not bound yet: the next one is the last.
    std::vector<Use> queue_;
    /// True while the queue is being emptied.
    bool binding_ = false;
    /// Depth of the body being bound (0: the player's own code).
    int depth_ = 0;
};

}  // namespace cppi::sema
