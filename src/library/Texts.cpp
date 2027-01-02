/// @file Texts.cpp
/// @brief The part of the library about std::string_view and the numbers of a text: std::stoi, std::stod....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "stod",
    "stof",
    "stoi",
    "stol",
    "stold",
    "stoll",
    "stoul",
    "stoull",
    "string_view",
    "sv",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::string_view ---------------------------------------------------------------------
    // Letters that are somewhere else, in a literal or in a string: it is made without copying them, and they must
    // be there while it is used.

    class string_view {
    public:
        typedef char value_type;
        typedef const char& reference;
        typedef const char& const_reference;
        typedef const char* iterator;
        typedef const char* const_iterator;
        typedef std::reverse_iterator<const char*> reverse_iterator;
        typedef std::reverse_iterator<const char*> const_reverse_iterator;
        typedef int size_type;
        enum { npos = -1 };

        constexpr string_view() : data_(0), size_(0) {}
        constexpr string_view(const char* text) : data_(text), size_(__length(text)) {}
        constexpr string_view(const char* text, int size) : data_(text), size_(size) {}
        constexpr string_view(const char* first, const char* last) : data_(first), size_(last - first) {}
        string_view(const string& text) : data_(text.data()), size_(text.size()) {}

        constexpr int size() const { return size_; }
        constexpr int length() const { return size_; }
        constexpr bool empty() const { return size_ == 0; }
        constexpr const char* data() const { return data_; }
        constexpr const char& operator[](int i) const {
            __cppi_check_index(i, size_);
            return data_[i];
        }
        constexpr const char& at(int i) const {
            if (i < 0 || i >= size_) {
                throw out_of_range("string_view::at: index out of range");
            }
            return data_[i];
        }
        constexpr const char& front() const { return (*this)[0]; }
        constexpr const char& back() const { return (*this)[size_ - 1]; }

        constexpr const char* begin() const { return data_; }
        constexpr const char* end() const { return data_ + size_; }
        constexpr const char* cbegin() const { return data_; }
        constexpr const char* cend() const { return data_ + size_; }
        reverse_iterator rbegin() const { return reverse_iterator(end()); }
        reverse_iterator rend() const { return reverse_iterator(begin()); }
        reverse_iterator crbegin() const { return rbegin(); }
        reverse_iterator crend() const { return rend(); }

        constexpr void remove_prefix(int count) {
            __cppi_check_index(count, size_ + 1);
            data_ += count;
            size_ -= count;
        }
        constexpr void remove_suffix(int count) {
            __cppi_check_index(count, size_ + 1);
            size_ -= count;
        }
        void swap(string_view& other) { std::swap(*this, other); }
        constexpr string_view substr(int position = 0, int count = npos) const {
            if (position < 0 || position > size_) {
                throw out_of_range("string_view: position out of range");
            }
            return string_view(data_ + position, count < 0 || count > size_ - position ? size_ - position : count);
        }

        constexpr int compare(string_view text) const { return __all().compare(text.__all()); }
        constexpr int compare(int position, int count, string_view text) const {
            return substr(position, count).compare(text);
        }
        constexpr bool starts_with(string_view text) const { return __all().has_at(0, text.__all()); }
        constexpr bool starts_with(char c) const { return size_ > 0 && data_[0] == c; }
        constexpr bool ends_with(string_view text) const { return __all().has_at(size_ - text.size_, text.__all()); }
        constexpr bool ends_with(char c) const { return size_ > 0 && data_[size_ - 1] == c; }
        constexpr bool contains(string_view text) const { return find(text) >= 0; }
        constexpr bool contains(char c) const { return __all().has(c); }

        constexpr int find(string_view text, int from = 0) const { return __all().find(text.__all(), from); }
        constexpr int find(char c, int from = 0) const { return find(string_view(&c, 1), from); }
        constexpr int rfind(string_view text, int from = npos) const { return __all().rfind(text.__all(), from); }
        constexpr int rfind(char c, int from = npos) const { return rfind(string_view(&c, 1), from); }
        constexpr int find_first_of(string_view letters, int from = 0) const {
            return __all().find_any(letters.__all(), from, true);
        }
        constexpr int find_first_of(char c, int from = 0) const { return find(c, from); }
        constexpr int find_first_not_of(string_view letters, int from = 0) const {
            return __all().find_any(letters.__all(), from, false);
        }
        constexpr int find_first_not_of(char c, int from = 0) const {
            return find_first_not_of(string_view(&c, 1), from);
        }
        constexpr int find_last_of(string_view letters, int from = npos) const {
            return __all().rfind_any(letters.__all(), from, true);
        }
        constexpr int find_last_of(char c, int from = npos) const { return rfind(c, from); }
        constexpr int find_last_not_of(string_view letters, int from = npos) const {
            return __all().rfind_any(letters.__all(), from, false);
        }
        constexpr int find_last_not_of(char c, int from = npos) const {
            return find_last_not_of(string_view(&c, 1), from);
        }

        constexpr __chars __all() const { return __chars(data_, size_); }

    private:
        const char* data_;
        int size_;
    };
    constexpr bool operator==(string_view a, string_view b) { return a.size() == b.size() && a.compare(b) == 0; }
    constexpr bool operator!=(string_view a, string_view b) { return !(a == b); }
    constexpr bool operator<(string_view a, string_view b) { return a.compare(b) < 0; }
    constexpr bool operator>(string_view a, string_view b) { return b < a; }
    constexpr bool operator<=(string_view a, string_view b) { return !(b < a); }
    constexpr bool operator>=(string_view a, string_view b) { return !(a < b); }
    strong_ordering operator<=>(string_view a, string_view b) { return __cppi_three_way(a.compare(b), 0); }
    ostream& operator<<(ostream& os, string_view text) {
        return os.__write == 0 ? os.write(text.data(), text.size()) : os.__as('s', 0, 0, text.data(), text.size());
    }

    namespace literals {
    namespace string_view_literals {
    constexpr string_view operator""sv(const char* text, size_t size) {
        return string_view(text, static_cast<int>(size));
    }
    }  // namespace string_view_literals
    using namespace string_view_literals;
    }  // namespace literals

    // --- Numbers in a text: std::stoi, std::stod... --------------------------------------------

    // What a letter is worth as a digit, or 99.
    int __digit(int c) {
        return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : 99;
    }

    // The whole number that `text` begins with, after the spaces, in `base`; 0 finds the base as in C++ code. `function` is the one that fails.
    unsigned long __read_whole(const string& text, size_t* used, int base, const char* function, bool& negative) {
        int i = text.find_first_not_of(" \t\n\v\f\r");
        i = i < 0 ? text.size() : i;
        const char* letters = text.c_str();
        negative = letters[i] == '-';
        if (letters[i] == '-' || letters[i] == '+') {
            ++i;
        }
        if ((base == 0 || base == 16) && letters[i] == '0' && (letters[i + 1] == 'x' || letters[i + 1] == 'X')) {
            base = 16;
            i += 2;
        } else if (base == 0) {
            base = letters[i] == '0' ? 8 : 10;
        }
        unsigned long value = 0;
        bool none = true;
        for (;; ++i) {
            const int digit = __digit(letters[i]);
            if (digit >= base) {
                break;
            }
            if (value > (18446744073709551615UL - digit) / base) {
                throw out_of_range(function);
            }
            value = value * base + digit;
            none = false;
        }
        if (none) {
            throw invalid_argument(function);
        }
        if (used != 0) {
            *used = i;
        }
        return value;
    }
    long __read_signed(const string& text, size_t* used, int base, const char* function, unsigned long most) {
        bool negative = false;
        unsigned long value = __read_whole(text, used, base, function, negative);
        if (value > most + (negative ? 1 : 0)) {
            throw out_of_range(function);
        }
        return static_cast<long>(negative ? 0 - value : value);
    }
    int stoi(const string& text, size_t* used = 0, int base = 10) {
        return static_cast<int>(__read_signed(text, used, base, "stoi", 2147483647));
    }
    long stol(const string& text, size_t* used = 0, int base = 10) {
        return __read_signed(text, used, base, "stol", 9223372036854775807);
    }
    long long stoll(const string& text, size_t* used = 0, int base = 10) {
        return __read_signed(text, used, base, "stoll", 9223372036854775807);
    }
    unsigned long stoul(const string& text, size_t* used = 0, int base = 10) {
        bool negative = false;
        unsigned long value = __read_whole(text, used, base, "stoul", negative);
        return negative ? 0 - value : value;
    }
    unsigned long long stoull(const string& text, size_t* used = 0, int base = 10) {
        bool negative = false;
        unsigned long value = __read_whole(text, used, base, "stoull", negative);
        return negative ? 0 - value : value;
    }

    // How many letters of `text` from `at` on write a number with decimals.
    int __decimal_length(const char* text, int at) {
        int i = at;
        if (text[i] == '-' || text[i] == '+') {
            ++i;
        }
        int digits = 0;
        for (bool point = false; (text[i] >= '0' && text[i] <= '9') || (text[i] == '.' && !point); ++i) {
            point = point || text[i] == '.';
            digits += text[i] != '.' ? 1 : 0;
        }
        if (digits == 0) {
            return 0;
        }
        if (text[i] == 'e' || text[i] == 'E') {
            int k = text[i + 1] == '-' || text[i + 1] == '+' ? i + 2 : i + 1;
            if (text[k] >= '0' && text[k] <= '9') {
                for (i = k; text[i] >= '0' && text[i] <= '9';) {
                    ++i;
                }
            }
        }
        return i - at;
    }
    // The number with decimals that the first `length` letters of `text` write.
    double __decimal(const char* text, int length) {
        const int sign = text[0] == '-' || text[0] == '+' ? 1 : 0;
        const double value = __cppi_parse_double(text + sign, length - sign);
        return text[0] == '-' ? -value : value;
    }
    double __read_decimal(const string& text, size_t* used, const char* function, double most) {
        int at = text.find_first_not_of(" \t\n\v\f\r");
        int length = at < 0 ? 0 : __decimal_length(text.c_str(), at);
        if (length == 0) {
            throw invalid_argument(function);
        }
        double value = __decimal(text.c_str() + at, length);
        if (value > most || value < -most) {
            throw out_of_range(function);
        }
        if (used != 0) {
            *used = at + length;
        }
        return value;
    }
    double stod(const string& text, size_t* used = 0) { return __read_decimal(text, used, "stod", 1.7976931348623157e308); }
    long double stold(const string& text, size_t* used = 0) {
        return __read_decimal(text, used, "stold", 1.7976931348623157e308);
    }
    float stof(const string& text, size_t* used = 0) {
        return static_cast<float>(__read_decimal(text, used, "stof", 3.4028234663852886e38));
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::texts() noexcept {
    return {LibraryPart::Topic::Texts, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
