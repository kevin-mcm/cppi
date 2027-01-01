#pragma once

/// @file InsideClass.hpp
/// @brief Guards for binding code as if it were written inside a class.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/AnalysisContext.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace cppi::sema {

/// While it exists, the names of a class are visible (its types and its static
/// members), and around them those of the classes that it is a member of.
class ClassNames {
public:
    /// @param ctx    The shared analysis state.
    /// @param record The class; nothing changes without one.
    ClassNames(AnalysisContext& ctx, std::optional<std::uint32_t> record) : ctx_(ctx) { enter(record); }
    ClassNames(const ClassNames&) = delete;
    ClassNames& operator=(const ClassNames&) = delete;
    ClassNames(ClassNames&&) = delete;
    ClassNames& operator=(ClassNames&&) = delete;
    ~ClassNames() {
        for (; scopes_ > 0; --scopes_) {
            ctx_.symbols.leave_namespace();
        }
    }

private:
    /// Opens the scopes of the classes around `record`, and its own.
    void enter(std::optional<std::uint32_t> record) {
        if (!record) {
            return;
        }
        enter(ctx_.types.record_at(*record).outer);
        if (Scope* const names = ctx_.types.record_at(*record).statics) {
            ctx_.symbols.enter_scope(names);
            ++scopes_;
        }
    }

    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// Scopes opened.
    int scopes_ = 0;
};

/// While it exists, what is bound can use the private members of a class, but it has no `this`.
class ClassAccess {
public:
    /// @param ctx    The shared analysis state.
    /// @param record The class.
    ClassAccess(AnalysisContext& ctx, std::uint32_t record) : fn_(ctx.fn) {
        if (fn_ != nullptr) {
            record_ = std::exchange(fn_->record, record);
            has_this_ = std::exchange(fn_->has_this, false);
        }
    }
    ClassAccess(const ClassAccess&) = delete;
    ClassAccess& operator=(const ClassAccess&) = delete;
    ClassAccess(ClassAccess&&) = delete;
    ClassAccess& operator=(ClassAccess&&) = delete;
    ~ClassAccess() {
        if (fn_ != nullptr) {
            fn_->record = record_;
            fn_->has_this = has_this_;
        }
    }

private:
    /// The function being bound.
    FunctionContext* fn_;
    /// Its own class.
    std::optional<std::uint32_t> record_;
    /// Whether it has a `this`.
    bool has_this_ = true;
};

/// While it exists, the default initializer of a data member is bound: it sees the names of where
/// it is written, not the ones of the code that builds the object, which is `*this` for it.
class DefaultMemberInit {
public:
    /// @param ctx    The shared analysis state.
    /// @param record The class.
    /// @param field  The data member.
    /// @param object The object being built; it has to outlive this.
    DefaultMemberInit(AnalysisContext& ctx, std::uint32_t record, const FieldInfo& field, const BExpr& object)
        : ctx_(ctx), visible_(ctx.symbols.isolate(*field.default_home)), access_(ctx, record) {
        ctx_.fn->has_this = true;
        const_this_ = std::exchange(ctx_.fn->const_this, false);
        object_ = std::exchange(ctx_.fn->object, &object);
    }
    DefaultMemberInit(const DefaultMemberInit&) = delete;
    DefaultMemberInit& operator=(const DefaultMemberInit&) = delete;
    DefaultMemberInit(DefaultMemberInit&&) = delete;
    DefaultMemberInit& operator=(DefaultMemberInit&&) = delete;
    ~DefaultMemberInit() {
        ctx_.fn->object = object_;
        ctx_.fn->const_this = const_this_;
        ctx_.symbols.restore(std::move(visible_));
    }

private:
    /// The shared analysis state.
    AnalysisContext& ctx_;
    /// What was visible.
    std::vector<Scope*> visible_;
    /// The class.
    ClassAccess access_;
    /// Whether `*this` was const.
    bool const_this_ = false;
    /// What `*this` was.
    const BExpr* object_ = nullptr;
};

/// ClassNames and ClassAccess together: as code written directly in the class.
class InsideClass {
public:
    /// @param ctx    The shared analysis state.
    /// @param record The class.
    InsideClass(AnalysisContext& ctx, std::uint32_t record) : names_(ctx, record), access_(ctx, record) {}

private:
    /// What it names.
    ClassNames names_;
    /// What it can use.
    ClassAccess access_;
};

}  // namespace cppi::sema
