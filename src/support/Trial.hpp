#pragma once

/// @file Trial.hpp
/// @brief Something that the analysis tries to learn whether it is valid.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "support/DiagnosticSink.hpp"

#include <cstddef>

namespace cppi::detail {

/// Reports nothing while it lasts, and leaves no trace: that what it tries is not valid is an
/// answer ("this specialization is not the one"), not an error of the code around it.
class Trial {
public:
    /// @param sink Where the diagnostics would go.
    explicit Trial(DiagnosticSink& sink) noexcept
        : sink_(sink), dropped_before_(sink.dropped_errors()), errors_before_(sink.errors()) {
        sink_.mute();
    }
    Trial(const Trial&) = delete;
    Trial& operator=(const Trial&) = delete;
    Trial(Trial&&) = delete;
    Trial& operator=(Trial&&) = delete;
    ~Trial() {
        sink_.unmute();
        sink_.forget_errors(dropped_before_, errors_before_);
    }

    /// Has it found an error so far?
    [[nodiscard]] bool failed() const noexcept { return sink_.dropped_errors() != dropped_before_; }

private:
    /// Where the diagnostics would go.
    DiagnosticSink& sink_;
    /// The errors that it had counted before.
    std::size_t dropped_before_;
    std::size_t errors_before_;
};

}  // namespace cppi::detail
