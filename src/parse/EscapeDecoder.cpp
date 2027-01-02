/// @file EscapeDecoder.cpp
/// @brief Implementation of EscapeDecoder.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/EscapeDecoder.hpp"

#include <cctype>
#include <cstddef>
#include <cstdint>

namespace cppi::parse {

namespace {

/// The number of the hexadecimal digits that come after `body[i]`, `most` at most; `i` ends at the last one.
/// Nullopt if there are fewer than `least`.
std::optional<std::uint32_t> hexadecimal(std::string_view body, std::size_t& i, std::size_t least, std::size_t most) {
    std::uint32_t value = 0;
    std::size_t digits = 0;
    while (digits < most && i + 1 < body.size() && std::isxdigit(static_cast<unsigned char>(body[i + 1])) != 0) {
        const char h = body[++i];
        value = value * 16 + static_cast<std::uint32_t>(h <= '9' ? h - '0' : (h | 0x20) - 'a' + 10);
        ++digits;
    }
    return digits >= least ? std::optional(value) : std::nullopt;
}

/// Adds the character number `character` of Unicode to `out`; false if there is none.
bool append_utf8(std::string& out, std::uint32_t character) {
    if (character > 0x10FFFF || (character >= 0xD800 && character <= 0xDFFF)) {
        return false;
    }
    const auto byte = [&out](std::uint32_t bits) { out.push_back(static_cast<char>(bits)); };
    const auto following = [&byte, character](unsigned shift) { byte(0x80U | ((character >> shift) & 0x3FU)); };
    if (character < 0x80) {
        byte(character);
    } else if (character < 0x800) {
        byte(0xC0U | (character >> 6U));
        following(0);
    } else if (character < 0x10000) {
        byte(0xE0U | (character >> 12U));
        following(6);
        following(0);
    } else {
        byte(0xF0U | (character >> 18U));
        following(12);
        following(6);
        following(0);
    }
    return true;
}

}  // namespace

std::optional<std::string> EscapeDecoder::decode(std::string_view body) {
    std::string out;
    for (std::size_t i = 0; i < body.size(); ++i) {
        const char c = body[i];
        if (c != '\\') {
            out.push_back(c);
            continue;
        }
        if (++i >= body.size()) {
            return std::nullopt;
        }
        const char e = body[i];
        switch (e) {
            case 'n': out.push_back('\n'); break;
            case 't': out.push_back('\t'); break;
            case 'r': out.push_back('\r'); break;
            case 'a': out.push_back('\a'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'v': out.push_back('\v'); break;
            case '\\': out.push_back('\\'); break;
            case '\'': out.push_back('\''); break;
            case '"': out.push_back('"'); break;
            case '?': out.push_back('?'); break;
            case 'x': {
                const auto value = hexadecimal(body, i, 1, 2);
                if (!value) {
                    return std::nullopt;
                }
                out.push_back(static_cast<char>(*value));
                break;
            }
            case 'u':
            case 'U': {  // `\u00e9`, `\U0001F33E`: a character by its number
                const std::size_t digits = e == 'u' ? 4 : 8;
                const auto character = hexadecimal(body, i, digits, digits);
                if (!character || !append_utf8(out, *character)) {
                    return std::nullopt;
                }
                break;
            }
            default:
                if (e >= '0' && e <= '7') {
                    auto value = static_cast<unsigned>(e - '0');
                    std::size_t digits = 1;
                    while (i + 1 < body.size() && body[i + 1] >= '0' && body[i + 1] <= '7' && digits < 3) {
                        value = value * 8 + static_cast<unsigned>(body[++i] - '0');
                        ++digits;
                    }
                    out.push_back(static_cast<char>(value));
                    break;
                }
                out.push_back(e);  // it does not exist: as the compilers do, it is the letter
        }
    }
    return out;
}

bool EscapeDecoder::exists(std::string_view escape) noexcept {
    constexpr std::string_view letters = "ntrabfv\\'\"?xuU01234567";
    return escape.size() > 1 && letters.find(escape[1]) != std::string_view::npos;
}

}  // namespace cppi::parse
