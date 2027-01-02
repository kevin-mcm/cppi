/// @file VmTexts.cpp
/// @brief What the library asks the virtual machine about texts and numbers.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "sema/Intrinsics.hpp"
#include "support/MathFunctions.hpp"
#include "support/NumberFormat.hpp"
#include "vm/Vm.hpp"

#include <bit>
#include <limits>
#include <optional>
#include <string>

namespace cppi::detail {

using sema::Intrinsic;

std::optional<std::string> Vm::letters(std::int64_t from, std::int64_t length) {
    std::string text;
    if (concurrent_ && length > 0) {
        track(from, static_cast<std::uint32_t>(length), false);
        if (status_ != RunStatus::Running) {
            return std::nullopt;
        }
    }
    for (std::int64_t i = 0; i < length; ++i) {
        std::int64_t c = 0;
        const auto address = PackedPointer::address(from) + static_cast<std::uint32_t>(i);
        if (const auto f = memory_.load(PackedPointer::with_address(from, address), c); f != Memory::Fault::None) {
            fault(f, from);
            return std::nullopt;
        }
        text.push_back(static_cast<char>(c));
    }
    return text;
}

void Vm::text_intrinsic(Intrinsic which) {
    switch (which) {
        case Intrinsic::WriteChars: {
            const std::int64_t length = pop();
            const std::int64_t from = pop();
            if (const auto text = letters(from, length)) {
                write(*text);
            }
            break;
        }
        case Intrinsic::CopyChars: {
            const std::int64_t count = pop();
            const std::int64_t from = pop();
            const std::int64_t to = pop();
            if (count <= 0) {
                break;
            }
            const auto cells = static_cast<std::uint32_t>(count);
            if (concurrent_) {
                track(from, cells, false);
                track(to, cells, true);
            }
            if (const auto f = memory_.copy(to, from, cells); f != Memory::Fault::None) {
                fault(f, from);
            }
            break;
        }
        case Intrinsic::FormatDouble: {
            const char style = static_cast<char>(pop());
            const auto precision = static_cast<int>(pop());
            const double value = std::bit_cast<double>(pop());
            const std::int64_t out = pop();
            const std::string text = NumberFormat::format(value, precision, style);
            for (std::size_t i = 0; i < text.size(); ++i) {
                const auto address = PackedPointer::address(out) + static_cast<std::uint32_t>(i);
                if (const auto f = memory_.store(PackedPointer::with_address(out, address), text[i]);
                    f != Memory::Fault::None) {
                    fault(f, out);
                    return;
                }
            }
            push(static_cast<std::int64_t>(text.size()));
            break;
        }
        case Intrinsic::ParseDouble: {
            const std::int64_t length = pop();
            const std::int64_t from = pop();
            const auto text = letters(from, length);
            if (!text) {
                break;
            }
            // A number that does not fit in a double is an infinite one: the library knows that it was not written.
            const double value = NumberFormat::parse(*text).value_or(std::numeric_limits<double>::infinity());
            push(std::bit_cast<std::int64_t>(value));
            break;
        }
        case Intrinsic::Math: {
            const double y = std::bit_cast<double>(pop());
            const double x = std::bit_cast<double>(pop());
            push(std::bit_cast<std::int64_t>(MathFunctions::call(pop(), x, y)));
            break;
        }
        default: break;
    }
}

}  // namespace cppi::detail
