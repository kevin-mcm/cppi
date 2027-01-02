/// @file Streams.cpp
/// @brief The part of the library about how a stream writes and streams of text: std::setw, std::stringstream....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    ".flags(",          ".precision(",   ".setf(",         ".unsetf(",     ".width(",
    "<<boolalpha",      "<<dec",         "<<defaultfloat", "<<fixed",      "<<hex",
    "<<internal",       "<<left",        "<<noboolalpha",  "<<noshowbase", "<<noshowpoint",
    "<<noshowpos",      "<<noskipws",    "<<nouppercase",  "<<oct",        "<<right",
    "<<scientific",     "<<showbase",    "<<showpoint",    "<<showpos",    "<<skipws",
    "<<uppercase",      "<<ws",          "getline",        "iostream",     "istream",
    "istream_iterator", "istringstream", "ostringstream",  "setbase",      "setfill",
    "setprecision",     "setw",          "stringstream",
});

constexpr auto kUses = std::to_array<LibraryPart::Topic>({LibraryPart::Topic::Texts});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- How a stream writes: std::setw, std::fixed, std::hex... ------------------------------------

    // What a stream of text holds: where it reads and where it writes.
    struct __letters {
        string text;
        int in;
        int out;

        __letters(const string& start, int mode)
            : text(start), in(0), out((mode & (ios_base::app | ios_base::ate)) != 0 ? start.size() : 0) {}
        void reset(const string& start) {
            text = start;
            in = 0;
            out = 0;
        }
        void put(const char* letters, int count) {
            const int over = text.size() - out;  // there were letters here
            text.replace(out, over < count ? over : count, letters, count);
            out += count;
        }
    };

    void __send(ios_base& to, const char* text, int length) {
        if (length <= 0) {
            return;
        }
        if (to.__text != 0) {
            to.__text->put(text, length);
        } else {
            __cppi_write_chars(text, length);
        }
    }

    // Writes `text` in the width that was asked for. Its first `sign` letters can go before what fills it.
    void __fit(ios_base& to, const char* text, int length, int sign) {
        const int side = to.flags() & ios_base::adjustfield;
        const int before = side == ios_base::left ? length : side == ios_base::internal ? sign : 0;
        const char fill = to.fill();
        __send(to, text, before);
        for (int i = length; i < to.__width; ++i) {
            __send(to, &fill, 1);
        }
        __send(to, text + before, length - before);
        to.__width = 0;
    }

    // `bytes` is the size of a number with a sign, and zero for one without it.
    void __write_whole(ios_base& to, int bytes, long whole) {
        char letters[80];
        const int flags = to.flags();
        const int base = (flags & ios_base::hex) != 0 ? 16 : (flags & ios_base::oct) != 0 ? 8 : 10;
        const bool upper = (flags & ios_base::uppercase) != 0;
        const bool negative = base == 10 && bytes != 0 && whole < 0;
        unsigned long value = static_cast<unsigned long>(whole);
        if (negative) {
            value = 0 - value;
        } else if (bytes == 4) {
            value = static_cast<unsigned int>(value);
        } else if (bytes == 2) {
            value = static_cast<unsigned short>(value);
        }
        char* const end = letters + 80;
        char* const digits = __digits(value, base, upper, end);
        char* begin = digits;
        if (negative) {
            *--begin = '-';
        } else if (base == 10 && bytes != 0 && (flags & ios_base::showpos) != 0) {
            *--begin = '+';
        } else if (base != 10 && whole != 0 && (flags & ios_base::showbase) != 0) {
            if (base == 16) {
                *--begin = upper ? 'X' : 'x';
            }
            *--begin = '0';
        }
        __fit(to, begin, end - begin, digits - begin);
    }

    // With std::showpoint: the point, and zeros up to `digits` digits. Returns the new length.
    int __show_point(char* text, int length, int digits) {
        int end = 0;
        int count = 0;
        bool point = false;
        for (; end < length && text[end] != 'e'; ++end) {
            if (text[end] > '9') {
                return length;  // inf, nan
            }
            point = point || text[end] == '.';
            count += text[end] > '0' || (count > 0 && text[end] == '0') ? 1 : 0;
        }
        const int zeros = digits > max(count, 1) ? digits - max(count, 1) : 0;
        const int more = zeros + (point ? 0 : 1);
        for (int i = length; i > end; --i) {
            text[i - 1 + more] = text[i - 1];
        }
        for (int i = 0; i < more; ++i) {
            text[end + i] = i == 0 && !point ? '.' : '0';
        }
        return length + more;
    }

    void __write_decimal(ios_base& to, double number) {
        char letters[460];
        char* const text = letters + 1;
        const int flags = to.flags();
        const int style = flags & ios_base::floatfield;
        const char how = style == ios_base::fixed ? 'f' : style == ios_base::scientific ? 'e' : 'g';
        int length = __cppi_format_double(text, number, to.precision(), how);
        if ((flags & ios_base::showpoint) != 0) {
            length = __show_point(text, length, how == 'g' ? to.precision() : 0);
        }
        if ((flags & ios_base::uppercase) != 0) {
            for (int i = 0; i < length; ++i) {
                text[i] = static_cast<char>(text[i] >= 'a' ? text[i] - 32 : text[i]);
            }
        }
        if (text[0] != '-' && (flags & ios_base::showpos) != 0) {
            letters[0] = '+';
            __fit(to, letters, length + 1, 1);
        } else {
            __fit(to, text, length, text[0] == '-' ? 1 : 0);
        }
    }

    // What ios_base::__write is once a manipulator is used.
    void __write_as_told(ios_base& to, int kind, long whole, double number, const char* text, int length) {
        if (kind == 'd') {
            __write_decimal(to, number);
        } else if (kind == 's') {
            __fit(to, text, length, 0);
        } else if (kind == 'w') {
            __send(to, text, length);
        } else if (kind == 'b' && (to.flags() & ios_base::boolalpha) != 0) {
            __fit(to, whole != 0 ? "true" : "false", whole != 0 ? 4 : 5, 0);
        } else {
            __write_whole(to, kind == 'b' ? 8 : kind, whole);
        }
    }

    int ios_base::flags(int all) {
        const int before = flags();
        ios_base& state = __other == 0 ? *this : *__other;
        state.__flags = all ^ (skipws | dec);
        state.__write = &__write_as_told;
        return before;
    }
    int ios_base::setf(int on) { return flags(flags() | on); }
    int ios_base::setf(int on, int among) { return flags((flags() & ~among) | (on & among)); }
    void ios_base::unsetf(int off) { flags(flags() & ~off); }
    int ios_base::width(int letters) {
        const int before = __width;
        __width = letters;
        __write = &__write_as_told;
        return before;
    }
    int ios_base::precision(int digits) {
        const int before = precision();
        __precision = digits - 6;
        __write = &__write_as_told;
        return before;
    }

    ios_base& __set(ios_base& s, int on, int among) {
        s.setf(on, among);
        return s;
    }
    ios_base& dec(ios_base& s) { return __set(s, ios_base::dec, ios_base::basefield); }
    ios_base& hex(ios_base& s) { return __set(s, ios_base::hex, ios_base::basefield); }
    ios_base& oct(ios_base& s) { return __set(s, ios_base::oct, ios_base::basefield); }
    ios_base& fixed(ios_base& s) { return __set(s, ios_base::fixed, ios_base::floatfield); }
    ios_base& scientific(ios_base& s) { return __set(s, ios_base::scientific, ios_base::floatfield); }
    ios_base& defaultfloat(ios_base& s) { return __set(s, 0, ios_base::floatfield); }
    ios_base& left(ios_base& s) { return __set(s, ios_base::left, ios_base::adjustfield); }
    ios_base& right(ios_base& s) { return __set(s, ios_base::right, ios_base::adjustfield); }
    ios_base& internal(ios_base& s) { return __set(s, ios_base::internal, ios_base::adjustfield); }
    ios_base& boolalpha(ios_base& s) { return __set(s, ios_base::boolalpha, ios_base::boolalpha); }
    ios_base& noboolalpha(ios_base& s) { return __set(s, 0, ios_base::boolalpha); }
    ios_base& showbase(ios_base& s) { return __set(s, ios_base::showbase, ios_base::showbase); }
    ios_base& noshowbase(ios_base& s) { return __set(s, 0, ios_base::showbase); }
    ios_base& showpoint(ios_base& s) { return __set(s, ios_base::showpoint, ios_base::showpoint); }
    ios_base& noshowpoint(ios_base& s) { return __set(s, 0, ios_base::showpoint); }
    ios_base& showpos(ios_base& s) { return __set(s, ios_base::showpos, ios_base::showpos); }
    ios_base& noshowpos(ios_base& s) { return __set(s, 0, ios_base::showpos); }
    ios_base& skipws(ios_base& s) { return __set(s, ios_base::skipws, ios_base::skipws); }
    ios_base& noskipws(ios_base& s) { return __set(s, 0, ios_base::skipws); }
    ios_base& uppercase(ios_base& s) { return __set(s, ios_base::uppercase, ios_base::uppercase); }
    ios_base& nouppercase(ios_base& s) { return __set(s, 0, ios_base::uppercase); }
    ostream& operator<<(ostream& os, ios_base& (*manipulator)(ios_base&)) {
        manipulator(os);
        return os;
    }

    struct __setw {
        int width;
    };
    struct __setprecision {
        int digits;
    };
    struct __setfill {
        char fill;
    };
    struct __setbase {
        int base;
    };
    __setw setw(int width) { return __setw{width}; }
    __setprecision setprecision(int digits) { return __setprecision{digits}; }
    __setfill setfill(char fill) { return __setfill{fill}; }
    __setbase setbase(int base) { return __setbase{base}; }
    ostream& operator<<(ostream& os, __setw to) {
        os.width(to.width);
        return os;
    }
    ostream& operator<<(ostream& os, __setprecision to) {
        os.precision(to.digits);
        return os;
    }
    ostream& operator<<(ostream& os, __setfill to) {
        os.fill(to.fill);
        return os;
    }
    ostream& operator<<(ostream& os, __setbase to) {
        os << (to.base == 16 ? hex : to.base == 8 ? oct : dec);
        return os;
    }

    // --- Streams of text: std::stringstream, std::istringstream, std::ostringstream -----------------

    class istream : public ios_base {
    public:
        // Before reading: after the spaces, if they do not count. False if it cannot read.
        bool __ready(bool skip) {
            if (!good()) {
                setstate(failbit);
                return false;
            }
            if (skip) {
                int c = __now();
                while (c == ' ' || (c >= '\t' && c <= '\r')) {
                    c = __next();
                }
                if (c < 0) {
                    setstate(eofbit | failbit);
                    return false;
                }
            }
            return true;
        }
        // The letter that comes, or -1 after the last one. And the one after it.
        int __now() const {
            return __text->in < __text->text.size() ? static_cast<unsigned char>(__text->text.c_str()[__text->in]) : -1;
        }
        int __next() {
            ++__text->in;
            return __now();
        }

        int get() {
            const int c = __ready(false) ? __now() : -1;
            count_ = c < 0 ? 0 : 1;
            __text->in += count_;
            if (c < 0) {
                setstate(eofbit | failbit);
            }
            return c;
        }
        istream& get(char& c) {
            const int next = get();
            if (next >= 0) {
                c = static_cast<char>(next);
            }
            return *this;
        }
        int peek() {
            const int c = good() ? __now() : -1;
            count_ = 0;
            if (c < 0) {
                setstate(eofbit);
            }
            return c;
        }
        istream& unget() {
            clear(rdstate() & ~eofbit);
            if (good() && __text->in > 0) {
                --__text->in;
            } else {
                setstate(badbit);
            }
            return *this;
        }
        istream& putback(char) { return unget(); }
        istream& ignore(int count = 1, int until = -1) {
            count_ = 0;
            for (int c = __ready(false) ? __now() : -1; count_ < count; c = __now()) {
                if (c < 0) {
                    setstate(eofbit);
                    break;
                }
                ++__text->in;
                ++count_;
                if (c == until) {
                    break;
                }
            }
            return *this;
        }
        int gcount() const { return count_; }
        int tellg() const { return fail() ? -1 : __text->in; }
        istream& seekg(int at) {
            clear(rdstate() & ~eofbit);
            __text->in = at;
            return *this;
        }

    private:
        int count_;
    };
    istream& operator>>(istream& is, ios_base& (*manipulator)(ios_base&)) {
        manipulator(is);
        return is;
    }
    istream& operator>>(istream& is, istream& (*manipulator)(istream&)) { return manipulator(is); }
    istream& operator>>(istream& is, __setbase to) {
        is >> (to.base == 16 ? hex : to.base == 8 ? oct : dec);
        return is;
    }
    istream& ws(istream& is) {
        int c = is.__now();
        while (c == ' ' || (c >= '\t' && c <= '\r')) {
            c = is.__next();
        }
        if (c < 0) {
            is.setstate(ios_base::eofbit);
        }
        return is;
    }

    bool __can_read(istream& is) { return is.__ready((is.flags() & ios_base::skipws) != 0); }

    // Reads a whole number that is `most` or less. One that is not there gives 0, and one that does not fit, the nearest.
    template <class T>
    istream& __read_number(istream& is, T& out, unsigned long most, bool has_sign) {
        if (!__can_read(is)) {
            return is;
        }
        const int base = (is.flags() & ios_base::hex) != 0 ? 16 : (is.flags() & ios_base::oct) != 0 ? 8 : 10;
        int c = is.__now();
        const bool negative = c == '-';
        if (c == '-' || c == '+') {
            c = is.__next();
        }
        bool none = true;
        if (base == 16 && c == '0') {
            none = false;
            c = is.__next();
            c = c == 'x' || c == 'X' ? is.__next() : c;
        }
        unsigned long value = 0;
        bool fits = true;
        for (int digit = __digit(c); digit < base; digit = __digit(c)) {
            fits = fits && value <= (18446744073709551615UL - digit) / base;
            value = value * base + digit;
            none = false;
            c = is.__next();
        }
        if (c < 0) {
            is.setstate(ios_base::eofbit);
        }
        if (none || !fits || value > most + (negative && has_sign ? 1 : 0)) {
            is.setstate(ios_base::failbit);
            value = none ? 0 : negative && has_sign ? most + 1 : most;
        }
        out = static_cast<T>(negative ? 0 - value : value);
        return is;
    }
    istream& operator>>(istream& is, int& out) { return __read_number(is, out, 2147483647, true); }
    istream& operator>>(istream& is, short& out) { return __read_number(is, out, 32767, true); }
    istream& operator>>(istream& is, long& out) { return __read_number(is, out, 9223372036854775807, true); }
    istream& operator>>(istream& is, unsigned int& out) { return __read_number(is, out, 4294967295, false); }
    istream& operator>>(istream& is, unsigned short& out) { return __read_number(is, out, 65535, false); }
    istream& operator>>(istream& is, unsigned long& out) {
        return __read_number(is, out, 18446744073709551615UL, false);
    }
    istream& operator>>(istream& is, double& out) {
        if (!__can_read(is)) {
            return is;
        }
        const char* text = is.__text->text.c_str();
        const int length = __decimal_length(text, is.__text->in);
        out = length == 0 ? 0 : __decimal(text + is.__text->in, length);
        is.__text->in += length;
        if (length == 0 || out > 1.7976931348623157e308 || out < -1.7976931348623157e308) {
            is.setstate(ios_base::failbit);
        }
        if (is.__now() < 0) {
            is.setstate(ios_base::eofbit);
        }
        return is;
    }
    istream& operator>>(istream& is, char& out) {
        if (__can_read(is)) {
            out = static_cast<char>(is.__now());
            is.__next();
        }
        return is;
    }
    istream& operator>>(istream& is, string& out) {
        if (!__can_read(is)) {
            return is;
        }
        out.clear();
        int c = is.__now();
        for (; c >= 0 && c != ' ' && !(c >= '\t' && c <= '\r'); c = is.__next()) {
            out.push_back(static_cast<char>(c));
        }
        if (c < 0) {
            is.setstate(out.empty() ? ios_base::eofbit | ios_base::failbit : ios_base::eofbit);
        }
        return is;
    }
    istream& operator>>(istream& is, bool& out) {
        if ((is.flags() & ios_base::boolalpha) == 0) {
            int number = 0;
            is >> number;
            if (number != 0 && number != 1) {
                is.setstate(ios_base::failbit);
            }
            out = number != 0;
            return is;
        }
        if (__can_read(is)) {
            const __chars text(is.__text->text.c_str(), is.__text->text.size());
            out = text.has_at(is.__text->in, "true");
            if (out || text.has_at(is.__text->in, "false")) {
                is.__text->in += out ? 4 : 5;
            } else {
                is.setstate(ios_base::failbit);
            }
        }
        return is;
    }

    // The letters up to `until`, which is not one of them: a line, or a part of it.
    istream& getline(istream& is, string& line, char until = '\n') {
        if (!is.__ready(false)) {
            return is;
        }
        __letters& all = *is.__text;
        const int from = all.in;
        const int end = all.text.find(until, from);
        line = all.text.substr(from, end < 0 ? string::npos : end - from);
        all.in = end < 0 ? all.text.size() : end + 1;
        if (end < 0) {
            is.setstate(line.empty() ? ios_base::eofbit | ios_base::failbit : ios_base::eofbit);
        }
        return is;
    }

    class istringstream : public istream {
    public:
        istringstream() : istringstream(string()) {}
        explicit istringstream(const string& text, int = 0) : istream(), letters_(text, 0) { __text = &letters_; }
        string str() const { return letters_.text; }
        void str(const string& text) { letters_.reset(text); }

    private:
        __letters letters_;
    };
    class ostringstream : public ostream {
    public:
        ostringstream() : ostringstream(string()) {}
        explicit ostringstream(const string& text, int mode = 0) : ostream(), letters_(text, mode) {
            __text = &letters_;
            __write = &__write_as_told;
        }
        string str() const { return letters_.text; }
        void str(const string& text) { letters_.reset(text); }
        int tellp() const { return letters_.out; }

    private:
        __letters letters_;
    };
    // The one that reads asks the one that writes for its state, so that both have the same.
    class iostream : public istream, public ostream {
    public:
        using ostream::bad;
        using ostream::clear;
        using ostream::eof;
        using ostream::fail;
        using ostream::fill;
        using ostream::flags;
        using ostream::good;
        using ostream::precision;
        using ostream::rdstate;
        using ostream::setf;
        using ostream::setstate;
        using ostream::unsetf;
        using ostream::width;
        explicit operator bool() const { return !fail(); }
        bool operator!() const { return fail(); }
    };
    class stringstream : public iostream {
    public:
        stringstream() : stringstream(string()) {}
        explicit stringstream(const string& text, int mode = 0) : iostream(), letters_(text, mode) {
            istream::__text = &letters_;
            istream::__other = static_cast<ostream*>(this);
            ostream::__text = &letters_;
            ostream::__write = &__write_as_told;
        }
        string str() const { return letters_.text; }
        void str(const string& text) { letters_.reset(text); }
        int tellp() const { return letters_.out; }

    private:
        __letters letters_;
    };

    // Reads the values of a stream, one after another. One that is made without a stream is the end.
    template <class T>
    class istream_iterator {
    public:
        typedef T value_type;
        typedef const T* pointer;
        typedef const T& reference;
        typedef ptrdiff_t difference_type;

        istream_iterator() : in_(0), value_() {}
        istream_iterator(istream& in) : in_(&in), value_() { ++*this; }
        const T& operator*() const { return value_; }
        const T* operator->() const { return &value_; }
        istream_iterator& operator++() {
            if (!(*in_ >> value_)) {
                in_ = 0;
            }
            return *this;
        }
        istream_iterator operator++(int) {
            istream_iterator before = *this;
            ++*this;
            return before;
        }
        bool operator==(const istream_iterator& other) const { return in_ == other.in_; }
        bool operator!=(const istream_iterator& other) const { return in_ != other.in_; }

    private:
        istream* in_;
        T value_;
    };
}
)cppi";

}  // namespace

LibraryPart LibraryParts::streams() noexcept {
    return {LibraryPart::Topic::Streams, kSource, kNames, nullptr, kUses};
}

}  // namespace cppi::library
