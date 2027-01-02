/// @file Formats.cpp
/// @brief The part of the library about std::format, std::print and std::println.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "<<format",
    "<<print",
    "<<println",
    "format_context",
    "format_error",
    "format_parse_context",
    "format_to",
    "formattable",
    "formatted_size",
    "formatter",
});

constexpr auto kUses = std::to_array<LibraryPart::Topic>({LibraryPart::Topic::Iterators});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::format, std::print and std::println ----------------------------------------------------
    // The text with the `{}` is read while the program runs: a wrong one throws std::format_error.

    class format_error : public runtime_error {
    public:
        explicit format_error(const char* message) : runtime_error(message) {}
        explicit format_error(const string& message) : runtime_error(message) {}
    };

    // The text of a call, which a compiler checks: it cannot be a std::string.
    struct __format_text {
        __chars all;

        __format_text(const char* text) : all(text) {}
        __format_text(const string& text) = delete;
    };

    // What a formatter reads: what is after the `:` in `{:>8.2f}`, up to the `}`.
    class format_parse_context {
    public:
        typedef const char* iterator;
        typedef const char* const_iterator;

        explicit format_parse_context(const string& text) : at_(text.begin()), end_(text.end()) {}
        const char* begin() const { return at_; }
        const char* end() const { return end_; }
        void advance_to(const char* at) { at_ = at; }

    private:
        const char* at_;
        const char* end_;
    };
    // Where it writes.
    class format_context {
    public:
        typedef back_insert_iterator<string> iterator;

        explicit format_context(string& out) : out_(out) {}
        iterator out() { return iterator(out_); }
        void advance_to(iterator) {}
        string& __text() { return out_; }

    private:
        string& out_;
    };

    // How to write a value: `*^+#012.3x` has all of it.
    struct __format_spec {
        char fill;
        char side;  // one of `<^>`, or 0
        char sign;  // one of `+- `, or 0
        bool base;
        bool zeros;
        int width;
        int precision;  // -1 if it is not said
        char type;      // 0 if it is not said

        __format_spec() : fill(' '), side(0), sign(0), base(false), zeros(false), width(0), precision(-1), type(0) {}

        static bool is_side(char c) { return c == '<' || c == '^' || c == '>'; }
        const char* read(const char* at, const char* end) {
            if (end - at > 1 && is_side(at[1])) {
                fill = *at++;
                side = *at++;
            } else if (at != end && is_side(*at)) {
                side = *at++;
            }
            if (at != end && (*at == '+' || *at == '-' || *at == ' ')) {
                sign = *at++;
            }
            if (at != end && *at == '#') {
                base = true;
                ++at;
            }
            if (at != end && *at == '0') {
                zeros = true;
                ++at;
            }
            at = number(at, end, width);
            if (at != end && *at == '.') {
                const char* digits = ++at;
                precision = 0;
                at = number(at, end, precision);
                if (at == digits) {
                    throw format_error("format error: missing precision after '.'");
                }
            }
            if (at != end && *at != '}') {
                type = *at++;
            }
            return at;
        }
        static const char* number(const char* at, const char* end, int& out) {
            for (; at != end && *at >= '0' && *at <= '9'; ++at) {
                out = out * 10 + (*at - '0');
            }
            return at;
        }

        // Writes `text` in its width: on the `usual` side if none is said. Its first `head` letters are its sign.
        void fit(string& out, const char* text, int length, char usual, int head) const {
            const int more = width > length ? width - length : 0;
            if (zeros && side == 0 && usual == '>') {
                out.append(text, head);
                out.append(more, '0');
                out.append(text + head, length - head);
                return;
            }
            const char where = side == 0 ? usual : side;
            const int before = where == '<' ? 0 : where == '>' ? more : more / 2;
            out.append(before, fill);
            out.append(text, length);
            out.append(more - before, fill);
        }
        void text(string& out, const char* letters, int length) const {
            if (type != 0 && type != 's') {
                wrong("a text");
            }
            fit(out, letters, precision >= 0 && precision < length ? precision : length, '<', 0);
        }
        void whole(string& out, bool negative, unsigned long value) const {
            char letters[80];
            const int by = type == 0 || type == 'd' ? 10 : type == 'x' || type == 'X' ? 16 : type == 'b' || type == 'B' ? 2 : type == 'o' ? 8 : 0;
            if (by == 0 || precision >= 0) {
                wrong("a whole number");
            }
            char* const end = letters + 80;
            char* const digits = __digits(value, by, type == 'X', end);
            char* begin = digits;
            if (base && by != 10 && (by != 8 || value != 0)) {
                if (by != 8) {
                    *--begin = type;
                }
                *--begin = '0';
            }
            if (negative || sign == '+' || sign == ' ') {
                *--begin = negative ? '-' : sign;
            }
            fit(out, begin, end - begin, '>', digits - begin);
        }
        void decimal(string& out, double value) const {
            char letters[460];
            char* const text = letters + 1;
            const char how = type >= 'A' && type <= 'Z' ? static_cast<char>(type + 32) : type;
            if (how != 0 && how != 'f' && how != 'e' && how != 'g') {
                wrong("a number with decimals");
            }
            const int digits = precision < 0 && how != 0 ? 6 : precision;
            const int length = __cppi_format_double(text, value, digits, how == 0 ? 'g' : how);
            if (type != how) {
                for (int i = 0; i < length; ++i) {
                    text[i] = static_cast<char>(text[i] >= 'a' ? text[i] - 32 : text[i]);
                }
            }
            const bool plus = text[0] != '-' && (sign == '+' || sign == ' ');
            letters[0] = sign;
            const int head = plus || text[0] == '-' ? 1 : 0;
            if (zeros && (text[length - 1] == 'f' || text[length - 1] == 'n')) {  // inf, nan
                __format_spec spaces = *this;
                spaces.zeros = false;
                spaces.fit(out, plus ? letters : text, length + plus, '>', head);
                return;
            }
            fit(out, plus ? letters : text, length + plus, '>', head);
        }
        static void wrong(const char* value) {
            throw format_error(string("format error: this is not a way to write ") + value);
        }
    };

    // How std::format writes a value. A program can say it for its classes: `template <> struct std::formatter<Cow>`.
    template <class T>
    struct formatter {
        typedef T __common;
        constexpr const char* parse(format_parse_context& context) {
            return spec_.read(context.begin(), context.end());
        }
        format_context::iterator format(const T& value, format_context& context) const {
            string& out = context.__text();
            if constexpr (__cppi_is_same<T, bool>()) {
                if (spec_.type == 0 || spec_.type == 's') {
                    spec_.text(out, value ? "true" : "false", value ? 4 : 5);
                } else {
                    spec_.whole(out, false, value ? 1 : 0);
                }
            } else if constexpr (__cppi_is_same<T, char>()) {
                if (spec_.type == 0 || spec_.type == 'c') {
                    spec_.fit(out, &value, 1, '<', 0);
                } else {
                    spec_.whole(out, value < 0, value < 0 ? 0 - static_cast<unsigned long>(value) : value);
                }
            } else if constexpr (__cppi_is_integral<T>()) {
                if (spec_.type == 'c') {
                    const char letter = static_cast<char>(value);
                    spec_.fit(out, &letter, 1, '<', 0);
                } else if constexpr (__cppi_is_signed<T>()) {
                    spec_.whole(out, value < 0, value < 0 ? 0 - static_cast<unsigned long>(value) : value);
                } else {
                    spec_.whole(out, false, value);
                }
            } else if constexpr (__cppi_is_floating_point<T>()) {
                spec_.decimal(out, value);
            } else {
                const __chars letters(value);
                spec_.text(out, letters.data, letters.size);
            }
            return context.out();
        }

        __format_spec spec_;
    };

    // A class without a formatter of its own. One that it takes from another type keeps the name of that type.
    template <class T>
    concept __unformatted = __cppi_is_same<typename formatter<T>::__common, T>();
    // Numbers, texts and the classes that say how they are written.
    template <class T, class Letter>
    concept formattable = __cppi_is_same<Letter, char>() &&
                          (__cppi_is_arithmetic<T>() || requires(const T& value) { __chars(value); } || !__unformatted<T>);

    // The number that a `{}` inside another one stands for: `{:{}}`.
    template <class T>
    int __format_number(const T& value) {
        if constexpr (__cppi_is_integral<T>()) {
            return static_cast<int>(value);
        } else {
            return -1;
        }
    }

    template <class T>
    void __format_one(string& out, const string& how, const T& value) {
        formatter<T> writer;
        format_parse_context from(how);
        if (writer.parse(from) != how.end()) {
            throw format_error("format error: what is between { and } is not complete");
        }
        format_context to(out);
        writer.format(value, to);
    }
    void __format_one(string& out, const string& how, const char* value) {
        __format_spec spec;
        if (spec.read(how.begin(), how.end()) != how.end()) {
            throw format_error("format error: what is between { and } is not complete");
        }
        spec.text(out, value, __length(value));
    }

    // Which argument the `{` at `at` names: a number, or the next one. Moves `at` after it.
    int __format_which(__chars text, int& at, int& next, int count) {
        int which = 0;
        const int from = at;
        for (; at < text.size && text.data[at] >= '0' && text.data[at] <= '9'; ++at) {
            which = which * 10 + (text.data[at] - '0');
        }
        if (at != from && next > 0) {
            throw format_error("format error: {} and {0} cannot go together");
        }
        if (at == from) {
            if (next < 0) {
                throw format_error("format error: {} and {0} cannot go together");
            }
            which = next++;
        } else {
            next = -1;
        }
        if (which >= count) {
            throw format_error("format error: there is no value for a {}");
        }
        return which;
    }

    template <class... Args>
    void __format_all(string& out, __chars text, const Args&... args) {
        const int numbers[] = {__format_number(args)..., 0};
        const int count = sizeof...(Args);
        int next = 0;
        int plain = 0;  // from here on, nothing is written yet
        for (int i = 0; i < text.size; ++i) {
            const char c = text.data[i];
            if (c != '{' && c != '}') {
                continue;
            }
            out.append(text.data + plain, i - plain);
            plain = i + 1;
            if (i + 1 < text.size && text.data[i + 1] == c) {  // `{{` is a brace
                ++i;
                continue;
            }
            if (c == '}') {
                throw format_error("format error: a } alone: write }}");
            }
            ++i;
            const int which = __format_which(text, i, next, count);
            string how;
            if (i < text.size && text.data[i] == ':') {
                for (++i; i < text.size && text.data[i] != '}'; ++i) {
                    if (text.data[i] != '{') {
                        how.push_back(text.data[i]);
                        continue;
                    }
                    ++i;
                    const int number = numbers[__format_which(text, i, next, count)];
                    if (number < 0) {
                        throw format_error("format error: a width must be a whole number");
                    }
                    how += to_string(number);
                }
            }
            if (i >= text.size || text.data[i] != '}') {
                throw format_error("format error: a { without its }");
            }
            plain = i + 1;
            int k = 0;
            ((k++ == which ? __format_one(out, how, args) : void()), ...);
        }
        out.append(text.data + plain, text.size - plain);
    }

    template <formattable<char>... Args>
    string format(__format_text text, const Args&... args) {
        string out;
        __format_all(out, text.all, args...);
        return out;
    }
    template <class Out, formattable<char>... Args>
    Out format_to(Out out, __format_text text, const Args&... args) {
        string letters;
        __format_all(letters, text.all, args...);
        for (char c : letters) {
            *out = c;
            ++out;
        }
        return out;
    }
    template <formattable<char>... Args>
    int formatted_size(__format_text text, const Args&... args) {
        return format(text, args...).size();
    }

    template <formattable<char>... Args>
    void print(ostream& os, __format_text text, const Args&... args) {
        const string out = format(text, args...);
        os.write(out.data(), out.size());
    }
    template <formattable<char>... Args>
    void print(__format_text text, const Args&... args) {
        print(cout, text, args...);
    }
    template <formattable<char>... Args>
    void println(ostream& os, __format_text text, const Args&... args) {
        string out = format(text, args...);
        out.push_back('\n');
        os.write(out.data(), out.size());
    }
    template <formattable<char>... Args>
    void println(__format_text text, const Args&... args) {
        println(cout, text, args...);
    }
    void println(ostream& os) { os.put('\n'); }
    void println() { cout.put('\n'); }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::formats() noexcept {
    return {LibraryPart::Topic::Formats, kSource, kNames, nullptr, kUses};
}

}  // namespace cppi::library
