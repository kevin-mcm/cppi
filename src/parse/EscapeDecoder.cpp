/// @file EscapeDecoder.cpp
/// @brief Implementation of EscapeDecoder.hpp.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "parse/EscapeDecoder.hpp"

#include <cctype>

namespace cppi::parse {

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
                unsigned value = 0;
                std::size_t digits = 0;
                while (i + 1 < body.size() && std::isxdigit(static_cast<unsigned char>(body[i + 1])) != 0 &&
                       digits < 2) {
                    const char h = body[++i];
                    value = value * 16 + static_cast<unsigned>(h <= '9' ? h - '0' : (h | 0x20) - 'a' + 10);
                    ++digits;
                }
                if (digits == 0) {
                    return std::nullopt;
                }
                out.push_back(static_cast<char>(value));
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
                return std::nullopt;
        }
    }
    return out;
}

}  // namespace cppi::parse
