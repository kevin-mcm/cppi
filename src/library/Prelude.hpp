#pragma once

/// @file Prelude.hpp
/// @brief The small standard library cppi offers (std::cout, std::string,
/// std::vector, std::sort...), written in the same C++ subset the interpreter
/// runs.
///
/// It is compiled before every program, outside the level's feature rules, and
/// its code is free and invisible to debuggers.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include <string_view>

namespace cppi::library {

/// The source code of the standard library prelude.
class Prelude {
public:
    /// The prelude's C++ source, compiled before the player's code.
    [[nodiscard]] static std::string_view source() noexcept;
    /// The part about threads, locks, atomics and time: compiled after source(),
    /// and only for the programs that use it, which pay for it in time.
    [[nodiscard]] static std::string_view concurrency() noexcept;
    /// True if `source`, a program, has a word that can name something of concurrency().
    [[nodiscard]] static bool needs_concurrency(std::string_view source) noexcept;
};

}  // namespace cppi::library
