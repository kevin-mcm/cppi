/// @file Prelude.cpp
/// @brief Implementation of Prelude.hpp.
///
/// @author kevin-mcm <kevincardenasmiranda9@gmail.com>
/// @date 2026-10-08

#include "library/Prelude.hpp"

namespace cppi::library {

namespace {

// Kept free of string literals: they would cost operations at startup.
constexpr std::string_view kSource = R"cpp(
    using size_t = unsigned long;
    using ptrdiff_t = long;
    namespace std {

    using size_t = unsigned long;
    using nullptr_t = decltype(nullptr);
    using ptrdiff_t = long;

    // --- Output -------------------------------------------------------------------

    constexpr int __length(const char* text) {
        int length = 0;
        while (text[length] != 0) {
            ++length;
        }
        return length;
    }

    struct __letters;  // what a stream of text holds

    // What all the streams have. It is zero until a manipulator or a stream of text says something else: then
    // `__write` is the function that writes, which comes with the part of the library about streams.
    class ios_base {
    public:
        typedef int fmtflags;
        typedef int iostate;
        typedef int openmode;
        enum {
            boolalpha = 1,
            dec = 2,
            fixed = 4,
            hex = 8,
            internal = 16,
            left = 32,
            oct = 64,
            right = 128,
            scientific = 256,
            showbase = 512,
            showpoint = 1024,
            showpos = 2048,
            skipws = 4096,
            uppercase = 16384,
            adjustfield = 176,
            basefield = 74,
            floatfield = 260
        };
        enum { goodbit = 0, badbit = 1, eofbit = 2, failbit = 4 };
        enum { app = 1, ate = 2, in = 8, out = 16 };

        ios_base() = default;
        ios_base(const ios_base&) = delete;
        ios_base& operator=(const ios_base&) = delete;

        int flags() const { return (__other == 0 ? __flags : __other->__flags) ^ (skipws | dec); }
        int flags(int all);  // these say how to write: they are with the manipulators
        int setf(int on);
        int setf(int on, int among);
        void unsetf(int off);
        int width() const { return __width; }
        int width(int letters);
        int precision() const { return __precision + 6; }
        int precision(int digits);
        char fill() const { return static_cast<char>(' ' + __fill); }
        char fill(char c) {
            const char before = fill();
            __fill = c - ' ';
            return before;
        }

        int rdstate() const { return __other == 0 ? __state : __other->__state; }
        bool good() const { return rdstate() == goodbit; }
        bool eof() const { return (rdstate() & eofbit) != 0; }
        bool fail() const { return (rdstate() & (failbit | badbit)) != 0; }
        bool bad() const { return (rdstate() & badbit) != 0; }
        void clear(int state = goodbit) { (__other == 0 ? __state : __other->__state) = state; }
        void setstate(int state) { clear(rdstate() | state); }
        explicit operator bool() const { return !fail(); }
        bool operator!() const { return fail(); }

        static bool sync_with_stdio(bool = true) { return true; }

        void (*__write)(ios_base& to, int kind, long whole, double number, const char* text, int length);
        __letters* __text;
        ios_base* __other;  // the one that has the state of this one, if it is the half of a stream that reads and
                            // writes
        int __flags;
        int __width;
        int __precision;
        int __fill;
        int __state;
    };
    typedef ios_base ios;

    class ostream : public ios_base {
    public:
        ostream& put(char c) {
            if (__write != 0) {
                return __as('w', 0, 0, &c, 1);
            }
            __cppi_write_char(c);
            return *this;
        }
        ostream& write(const char* text, int count) {
            if (__write != 0) {
                return __as('w', 0, 0, text, count);
            }
            __cppi_write_chars(text, count);
            return *this;
        }
        ostream& flush() { return *this; }

        // `kind` tells which of the others is the value: a letter, or how many bytes a whole number with a sign has.
        ostream& __as(int kind, long whole, double number = 0, const char* text = 0, int length = 0) {
            __write(*this, kind, whole, number, text, length);
            return *this;
        }
    };
    struct __endl_t {};
    struct __flush_t {};
    ostream cout;
    ostream cerr;
    ostream clog;
    __endl_t endl;
    __flush_t flush;

    ostream& operator<<(ostream& os, int v) {
        if (os.__write != 0) {
            return os.__as(4, v);
        }
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, long v) {
        if (os.__write != 0) {
            return os.__as(8, v);
        }
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, unsigned int v) {
        if (os.__write != 0) {
            return os.__as(0, v);
        }
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, unsigned long v) {
        if (os.__write != 0) {
            return os.__as(0, static_cast<long>(v));
        }
        __cppi_write_ulong(v);
        return os;
    }
    ostream& operator<<(ostream& os, short v) {
        if (os.__write != 0) {
            return os.__as(2, v);
        }
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, unsigned short v) {
        if (os.__write != 0) {
            return os.__as(0, v);
        }
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, double v) {
        if (os.__write != 0) {
            return os.__as('d', 0, v);
        }
        __cppi_write_double(v);
        return os;
    }
    ostream& operator<<(ostream& os, char v) {
        if (os.__write != 0) {
            return os.__as('s', 0, 0, &v, 1);
        }
        __cppi_write_char(v);
        return os;
    }
    ostream& operator<<(ostream& os, unsigned char v) {
        return os << static_cast<char>(v);
    }
    ostream& operator<<(ostream& os, bool v) {
        if (os.__write != 0) {
            return os.__as('b', v ? 1 : 0);
        }
        __cppi_write_long(v ? 1 : 0);
        return os;
    }
    ostream& operator<<(ostream& os, const char* s) {
        if (os.__write != 0) {
            return os.__as('s', 0, 0, s, __length(s));
        }
        __cppi_write_string(s);
        return os;
    }
    ostream& operator<<(ostream& os, __endl_t) {
        return os.put('\n');
    }
    ostream& operator<<(ostream& os, __flush_t) {
        return os;
    }
    ostream& operator<<(ostream& os, ostream& (*manipulator)(ostream&)) {
        return manipulator(os);
    }

    // --- Concepts (C++20) ------------------------------------------------------------

    template <class T, class U>
    concept same_as = __cppi_is_same<T, U>();
    template <class T>
    concept integral = __cppi_is_integral<T>();
    template <class T>
    concept signed_integral = __cppi_is_integral<T>() && __cppi_is_signed<T>();
    template <class T>
    concept unsigned_integral = __cppi_is_integral<T>() && !__cppi_is_signed<T>();
    template <class T>
    concept floating_point = __cppi_is_floating_point<T>();
    template <class From, class To>
    concept convertible_to = __cppi_is_convertible<From, To>();
    template <class Derived, class Base>
    concept derived_from = __cppi_is_class<Derived>() && __cppi_is_base_of<Base, Derived>();

    // --- Small helpers ------------------------------------------------------------

    template <class T>
    constexpr const T& min(const T& a, const T& b) {
        return b < a ? b : a;
    }
    template <class T>
    constexpr const T& max(const T& a, const T& b) {
        return a < b ? b : a;
    }
    template <class T, class Less>
    constexpr const T& min(const T& a, const T& b, Less less) {
        return less(b, a) ? b : a;
    }
    template <class T, class Less>
    constexpr const T& max(const T& a, const T& b, Less less) {
        return less(a, b) ? b : a;
    }
    template <class T>
    void swap(T& a, T& b) {
        T t = std::move(a);
        a = std::move(b);
        b = std::move(t);
    }
    template <class T, class U = T>
    T exchange(T& object, U&& value) {
        T old = move(object);
        object = forward<U>(value);
        return old;
    }
    template <class T>
    const T& as_const(const T& object) {
        return object;
    }
    // The one that moves a range. It is here because every program that says std::move would bring the algorithms.
    template <class It, class Out>
    Out move(It first, It last, Out out) {
        for (; first != last; ++first) {
            *out = move(*first);
            ++out;
        }
        return out;
    }

    struct __from_key {};
    template <class A, class B>
    struct pair {
        typedef A first_type;
        typedef B second_type;

        A first;
        B second;
        pair() : first(), second() {}
        pair(const A& a, const B& b) : first(a), second(b) {}
        template <class C, class D>
        pair(const pair<C, D>& other) : first(other.first), second(other.second) {}
        template <class C, class D>
        pair(pair<C, D>&& other) : first(move(other.first)), second(move(other.second)) {}
        // What a map keeps: a key, and a value made of `args`.
        template <class K, class... Args>
        pair(__from_key, K&& key, Args&&... args) : first(forward<K>(key)), second(forward<Args>(args)...) {}
    };
    template <class A, class B>
    pair<A, B> make_pair(A a, B b) {
        return pair<A, B>(a, b);
    }
    // Compared member by member, first then second, with only the members'
    // == and < (as the standard specifies them before C++20).
    template <class A, class B>
    bool operator==(const pair<A, B>& x, const pair<A, B>& y) {
        return x.first == y.first && x.second == y.second;
    }
    template <class A, class B>
    bool operator!=(const pair<A, B>& x, const pair<A, B>& y) {
        return !(x == y);
    }
    template <class A, class B>
    bool operator<(const pair<A, B>& x, const pair<A, B>& y) {
        return x.first < y.first || (!(y.first < x.first) && x.second < y.second);
    }
    template <class A, class B>
    bool operator>(const pair<A, B>& x, const pair<A, B>& y) {
        return y < x;
    }
    template <class A, class B>
    bool operator<=(const pair<A, B>& x, const pair<A, B>& y) {
        return !(y < x);
    }
    template <class A, class B>
    bool operator>=(const pair<A, B>& x, const pair<A, B>& y) {
        return !(x < y);
    }

    // --- <compare> (C++20): what `a <=> b` returns ------------------------------------------
    // __value is -1 (less), 0 (equal or equivalent), 1 (greater) or 2 (unordered).
    // A category converts to a weaker one; each compares with the literal 0.
    struct partial_ordering {
        int __value;
    };
    struct weak_ordering {
        int __value;
        operator partial_ordering() const { return partial_ordering{__value}; }
    };
    struct strong_ordering {
        int __value;
        operator weak_ordering() const { return weak_ordering{__value}; }
        operator partial_ordering() const { return partial_ordering{__value}; }
    };
    bool operator==(partial_ordering o, int) {
        return o.__value == 0;
    }
    bool operator!=(partial_ordering o, int) {
        return o.__value != 0;
    }
    bool operator<(partial_ordering o, int) {
        return o.__value == -1;
    }
    bool operator<=(partial_ordering o, int) {
        return o.__value == -1 || o.__value == 0;
    }
    bool operator>(partial_ordering o, int) {
        return o.__value == 1;
    }
    bool operator>=(partial_ordering o, int) {
        return o.__value == 1 || o.__value == 0;
    }
    bool operator==(weak_ordering o, int) {
        return o.__value == 0;
    }
    bool operator!=(weak_ordering o, int) {
        return o.__value != 0;
    }
    bool operator<(weak_ordering o, int) {
        return o.__value < 0;
    }
    bool operator<=(weak_ordering o, int) {
        return o.__value <= 0;
    }
    bool operator>(weak_ordering o, int) {
        return o.__value > 0;
    }
    bool operator>=(weak_ordering o, int) {
        return o.__value >= 0;
    }
    bool operator==(strong_ordering o, int) {
        return o.__value == 0;
    }
    bool operator!=(strong_ordering o, int) {
        return o.__value != 0;
    }
    bool operator<(strong_ordering o, int) {
        return o.__value < 0;
    }
    bool operator<=(strong_ordering o, int) {
        return o.__value <= 0;
    }
    bool operator>(strong_ordering o, int) {
        return o.__value > 0;
    }
    bool operator>=(strong_ordering o, int) {
        return o.__value >= 0;
    }
    // `a <=> b` on numbers (sema calls these).
    strong_ordering __cppi_three_way(long a, long b) {
        return strong_ordering{a < b ? -1 : (b < a ? 1 : 0)};
    }
    partial_ordering __cppi_three_way_floating(double a, double b) {
        return partial_ordering{a < b ? -1 : (b < a ? 1 : (a == b ? 0 : 2))};
    }

    // The weaker of two categories.
    strong_ordering __weaker(strong_ordering, strong_ordering);
    weak_ordering __weaker(weak_ordering, weak_ordering);
    partial_ordering __weaker(partial_ordering, partial_ordering);

    // `a <=> b` of what pairs, tuples and containers hold: a type that only has `<` is enough.
    template <class T, class U>
    auto __order(const T& a, const U& b) {
        if constexpr (requires { a <=> b; }) {
            return a <=> b;
        } else {
            return weak_ordering{a < b ? -1 : b < a ? 1 : 0};
        }
    }
    template <class A, class B>
    auto operator<=>(const pair<A, B>& x, const pair<A, B>& y) -> decltype(__weaker(__order(x.first, y.first),
                                                                                    __order(x.second, y.second))) {
        auto first = __order(x.first, y.first);
        if (first != 0) {
            return first;
        }
        return __order(x.second, y.second);
    }

    // --- Function objects (<functional>) ------------------------------------------------

    // `less<int>` takes two ints; `less<>`, what it is given (C++14).
    template <class T = void>
    struct less {
        bool operator()(const T& a, const T& b) const { return a < b; }
    };
    template <>
    struct less<void> {
        typedef void is_transparent;

        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a < b;
        }
    };
    template <class T = void>
    struct greater {
        bool operator()(const T& a, const T& b) const { return a > b; }
    };
    template <>
    struct greater<void> {
        typedef void is_transparent;

        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a > b;
        }
    };
    template <class T = void>
    struct equal_to {
        bool operator()(const T& a, const T& b) const { return a == b; }
    };
    template <>
    struct equal_to<void> {
        typedef void is_transparent;

        template <class A, class B>
        bool operator()(const A& a, const B& b) const {
            return a == b;
        }
    };

    // --- std::initializer_list (C++11) ---------------------------------------------------
    // The compiler fills it from a braced list `{a, b}`: __first points at a
    // temporary array of the elements (destroyed at the end of the full-expression).
    template <class T>
    class initializer_list {
    public:
        typedef T value_type;
        typedef const T* iterator;
        typedef const T* const_iterator;
        typedef int size_type;

        initializer_list() : __first(0), __size(0) {}
        int size() const { return __size; }
        const T* begin() const { return __first; }
        const T* end() const { return __first + __size; }

        const T* __first;
        int __size;
    };
    template <class T>
    constexpr T min(initializer_list<T> list) {
        return min(list, less<T>());
    }
    template <class T>
    constexpr T max(initializer_list<T> list) {
        return max(list, less<T>());
    }
    template <class T, class Less>
    constexpr T min(initializer_list<T> list, Less less) {
        const T* best = list.begin();
        for (const T* i = list.begin(); i != list.end(); ++i) {
            if (less(*i, *best)) {
                best = i;
            }
        }
        return *best;
    }
    template <class T, class Less>
    constexpr T max(initializer_list<T> list, Less less) {
        const T* best = list.begin();
        for (const T* i = list.begin(); i != list.end(); ++i) {
            if (less(*best, *i)) {
                best = i;
            }
        }
        return *best;
    }

    // --- Iterators -------------------------------------------------------------------------

    template <class T>
    T&& declval();  // only for what is not run: decltype(declval<T>().size())

    template <class T>
    T __plain_value(const T&);
    // The type of what an iterator gives, without the reference.
    template <class It>
    using __element = decltype(__plain_value(*declval<It&>()));
    template <class It>
    concept __iterates = requires(It it) {
        *it;
        ++it;
    };
    // The kinds of iterator (C++20), each with what it adds to the one before.
    template <class It>
    concept input_iterator = __iterates<It>;
    template <class It>
    concept forward_iterator = input_iterator<It> && requires(It a, It b) { a == b; };
    template <class It>
    concept bidirectional_iterator = forward_iterator<It> && requires(It it) { --it; };
    template <class It>
    concept random_access_iterator = bidirectional_iterator<It> && requires(It it, int n) {
        it + n;
        it - it;
        it[n];
    };

    // How many elements there are between two iterators, and the iterator `n` elements after `at`.
    template <class It>
    int __steps(It first, It last) {
        if constexpr (requires { last - first; }) {
            return last - first;
        } else {
            int n = 0;
            for (; first != last; ++first) {
                ++n;
            }
            return n;
        }
    }
    template <class It>
    It __ahead(It at, int n) {
        if constexpr (requires { at + n; }) {
            return at + n;
        } else {
            for (; n > 0; --n) {
                ++at;
            }
            if constexpr (requires { --at; }) {
                for (; n < 0; ++n) {
                    --at;
                }
            }
            return at;
        }
    }

    // Goes through the same elements from the last one to the first one.
    template <class It>
    class reverse_iterator {
    public:
        typedef It iterator_type;
        typedef __element<It> value_type;
        typedef int difference_type;

        reverse_iterator() : at_() {}
        explicit reverse_iterator(It at) : at_(at) {}
        template <class Other>
        reverse_iterator(const reverse_iterator<Other>& other) : at_(other.base()) {}

        It base() const { return at_; }
        decltype(auto) operator*() const {
            It before = at_;
            --before;
            return *before;
        }
        auto operator->() const { return &**this; }
        decltype(auto) operator[](int i) const { return *(*this + i); }
        reverse_iterator& operator++() {
            --at_;
            return *this;
        }
        reverse_iterator operator++(int) {
            reverse_iterator before = *this;
            --at_;
            return before;
        }
        reverse_iterator& operator--() {
            ++at_;
            return *this;
        }
        reverse_iterator operator--(int) {
            reverse_iterator before = *this;
            ++at_;
            return before;
        }
        reverse_iterator& operator+=(int n) {
            at_ -= n;
            return *this;
        }
        reverse_iterator& operator-=(int n) {
            at_ += n;
            return *this;
        }
        reverse_iterator operator+(int n) const { return reverse_iterator(at_ - n); }
        reverse_iterator operator-(int n) const { return reverse_iterator(at_ + n); }

    private:
        It at_;
    };
    template <class A, class B>
    auto operator-(const reverse_iterator<A>& a, const reverse_iterator<B>& b) {
        return b.base() - a.base();
    }
    template <class A, class B>
    bool operator==(const reverse_iterator<A>& a, const reverse_iterator<B>& b) {
        return a.base() == b.base();
    }
    template <class A, class B>
    bool operator!=(const reverse_iterator<A>& a, const reverse_iterator<B>& b) {
        return !(a.base() == b.base());
    }
    template <class A, class B>
    bool operator<(const reverse_iterator<A>& a, const reverse_iterator<B>& b) {
        return b.base() < a.base();
    }
    template <class A, class B>
    bool operator>(const reverse_iterator<A>& a, const reverse_iterator<B>& b) {
        return a.base() < b.base();
    }
    template <class A, class B>
    bool operator<=(const reverse_iterator<A>& a, const reverse_iterator<B>& b) {
        return !(a.base() < b.base());
    }
    template <class A, class B>
    bool operator>=(const reverse_iterator<A>& a, const reverse_iterator<B>& b) {
        return !(b.base() < a.base());
    }

    // --- Comparing containers ----------------------------------------------------------------
    // Element by element, in order. A container that says `__container` has all the operators.

    template <class C>
    bool __same_elements(const C& a, const C& b) {
        auto x = a.begin();
        auto y = b.begin();
        for (; x != a.end() && y != b.end(); ++x, ++y) {
            if (!(*x == *y)) {
                return false;
            }
        }
        return x == a.end() && y == b.end();
    }
    template <class C>
    bool __goes_before(const C& a, const C& b) {
        auto x = a.begin();
        auto y = b.begin();
        for (; x != a.end() && y != b.end(); ++x, ++y) {
            if (*x < *y) {
                return true;
            }
            if (*y < *x) {
                return false;
            }
        }
        return x == a.end() && y != b.end();
    }
    template <class C>
    concept __comparable = requires { typename C::__container; };
    template <__comparable C>
    bool operator==(const C& a, const C& b) {
        return a.size() == b.size() && __same_elements(a, b);
    }
    template <__comparable C>
    bool operator!=(const C& a, const C& b) {
        return !(a == b);
    }
    template <__comparable C>
    bool operator<(const C& a, const C& b) {
        return __goes_before(a, b);
    }
    template <__comparable C>
    bool operator>(const C& a, const C& b) {
        return b < a;
    }
    template <__comparable C>
    bool operator<=(const C& a, const C& b) {
        return !(b < a);
    }
    template <__comparable C>
    bool operator>=(const C& a, const C& b) {
        return !(a < b);
    }
    template <__comparable C>
    auto operator<=>(const C& a, const C& b) {
        typedef decltype(__order(*a.begin(), *b.begin())) Order;
        auto x = a.begin();
        auto y = b.begin();
        for (; x != a.end() && y != b.end(); ++x, ++y) {
            Order order = __order(*x, *y);
            if (order != 0) {
                return order;
            }
        }
        return Order{x != a.end() ? 1 : y != b.end() ? -1 : 0};
    }

    // --- Texts ---------------------------------------------------------------------------

    // A string or a view of one.
    template <class T>
    concept __text_like = requires(const T& text) {
        text.data();
        text.substr(0, 1);
    };

    // A text that is somewhere else: what the functions of a text take, be it a literal, a string or a view.
    struct __chars {
        const char* data;
        int size;

        constexpr __chars(const char* text) : data(text), size(__length(text)) {}
        constexpr __chars(const char* text, int length) : data(text), size(length) {}
        template <class T>
            requires __text_like<T>
        constexpr __chars(const T& text) : data(text.data()), size(text.size()) {}

        constexpr bool has(char c) const {
            for (int i = 0; i < size; ++i) {
                if (data[i] == c) {
                    return true;
                }
            }
            return false;
        }
        constexpr bool has_at(int at, __chars what) const {
            if (at < 0 || at + what.size > size) {
                return false;
            }
            for (int i = 0; i < what.size; ++i) {
                if (data[at + i] != what.data[i]) {
                    return false;
                }
            }
            return true;
        }
        // Where `what` is for the first time from `from` on, or for the last time up to `from`; -1 if it is not.
        constexpr int find(__chars what, int from) const {
            for (int i = from; i >= 0 && i + what.size <= size; ++i) {
                if (has_at(i, what)) {
                    return i;
                }
            }
            return -1;
        }
        constexpr int rfind(__chars what, int from) const {
            for (int i = from < 0 || from > size - what.size ? size - what.size : from; i >= 0; --i) {
                if (has_at(i, what)) {
                    return i;
                }
            }
            return -1;
        }
        // The first or the last letter that is, or is not, one of `letters`.
        constexpr int find_any(__chars letters, int from, bool one_of) const {
            for (int i = from; i >= 0 && i < size; ++i) {
                if (letters.has(data[i]) == one_of) {
                    return i;
                }
            }
            return -1;
        }
        constexpr int rfind_any(__chars letters, int from, bool one_of) const {
            for (int i = from < 0 || from >= size ? size - 1 : from; i >= 0; --i) {
                if (letters.has(data[i]) == one_of) {
                    return i;
                }
            }
            return -1;
        }
        // Negative if it goes before `other` in alphabetical order, zero if they are the same.
        constexpr int compare(__chars other) const {
            for (int i = 0; i < size && i < other.size; ++i) {
                if (data[i] != other.data[i]) {
                    return static_cast<unsigned char>(data[i]) < static_cast<unsigned char>(other.data[i]) ? -1 : 1;
                }
            }
            return size - other.size;
        }
    };

    // --- std::string -------------------------------------------------------------------

    class string {
    public:
        typedef char value_type;
        typedef char& reference;
        typedef const char& const_reference;
        typedef char* iterator;
        typedef const char* const_iterator;
        typedef std::reverse_iterator<char*> reverse_iterator;
        typedef std::reverse_iterator<const char*> const_reverse_iterator;
        typedef int size_type;
        enum { npos = -1 };  // a static member would cost operations at startup

        string() : data_(0), size_(0), capacity_(0) {}
        string(const char* text) : data_(0), size_(0), capacity_(0) { put(0, 0, text); }
        string(const char* text, int count) : data_(0), size_(0), capacity_(0) { put(0, 0, __chars(text, count)); }
        string(int count, char c) : data_(0), size_(0), capacity_(0) { fill(0, 0, count, c); }
        string(const string& other) : data_(0), size_(0), capacity_(0) { put(0, 0, other.all()); }
        string(const string& other, int position, int count = npos) : data_(0), size_(0), capacity_(0) {
            put(0, 0, other.part(position, count));
        }
        string(string&& other) : data_(other.data_), size_(other.size_), capacity_(other.capacity_) { other.release(); }
        string(initializer_list<char> letters) : data_(0), size_(0), capacity_(0) {
            put(0, 0, __chars(letters.begin(), letters.size()));
        }
        template <class It>
            requires __iterates<It>
        string(It first, It last) : data_(0), size_(0), capacity_(0) {
            append(first, last);
        }
        template <class T>
            requires __text_like<T>
        explicit string(const T& text) : data_(0), size_(0), capacity_(0) {
            put(0, 0, text);
        }
        ~string() { delete[] data_; }

        string& operator=(const string& other) { return this == &other ? *this : put(0, size_, other.all()); }
        string& operator=(string&& other) {
            if (this != &other) {
                delete[] data_;
                data_ = other.data_;
                size_ = other.size_;
                capacity_ = other.capacity_;
                other.release();
            }
            return *this;
        }
        string& operator=(const char* text) { return put(0, size_, text); }
        string& operator=(char c) { return fill(0, size_, 1, c); }
        string& operator=(initializer_list<char> letters) { return assign(letters.begin(), letters.size()); }
        template <class T>
            requires __text_like<T>
        string& operator=(const T& text) {
            return put(0, size_, text);
        }

        int size() const { return size_; }
        int length() const { return size_; }
        int capacity() const { return capacity_ < 15 ? 15 : capacity_; }
        int max_size() const { return 2147483647; }
        bool empty() const { return size_ == 0; }
        const char* c_str() const { return data_ == 0 ? "" : data_; }
        const char* data() const { return c_str(); }
        char* data() {
            reserve(1);
            return data_;
        }

        // The one after the last letter is '\0'.
        char& operator[](int i) {
            if (i != size_) {
                __cppi_check_index(i, size_);
            }
            return data()[i];
        }
        const char& operator[](int i) const {
            if (i != size_) {
                __cppi_check_index(i, size_);
            }
            return c_str()[i];
        }
        char& at(int i);  // defined after std::out_of_range
        const char& at(int i) const;
        char& front() { return at_end(0); }
        const char& front() const { return at_end(0); }
        char& back() { return at_end(size_ - 1); }
        const char& back() const { return at_end(size_ - 1); }

        char* begin() { return data_; }
        char* end() { return data_ + size_; }
        const char* begin() const { return data_; }
        const char* end() const { return data_ + size_; }
        const char* cbegin() const { return data_; }
        const char* cend() const { return data_ + size_; }
        reverse_iterator rbegin() { return reverse_iterator(end()); }
        reverse_iterator rend() { return reverse_iterator(begin()); }
        const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }
        const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }
        const_reverse_iterator crbegin() const { return rbegin(); }
        const_reverse_iterator crend() const { return rend(); }

        void reserve(int count) {
            if (count > capacity_) {
                grow(count);
            }
        }
        void shrink_to_fit() {}
        void resize(int count, char c = '\0') {
            if (count < size_) {
                put(count, size_ - count, __chars(data_, 0));
            } else {
                fill(size_, 0, count - size_, c);
            }
        }
        void clear() { put(0, size_, __chars(data_, 0)); }
        void push_back(char c) {
            if (size_ == capacity_) {
                grow(size_ + 1);
            }
            data_[size_] = c;
            ++size_;
            data_[size_] = 0;
        }
        void pop_back() {
            __cppi_check_index(size_ - 1, size_);
            --size_;
            data_[size_] = 0;
        }
        void swap(string& other) { std::swap(*this, other); }

        string& append(__chars text) { return put(size_, 0, text); }
        string& append(const char* text, int count) { return put(size_, 0, __chars(text, count)); }
        string& append(const string& text, int position, int count = npos) {
            return put(size_, 0, text.part(position, count));
        }
        string& append(int count, char c) { return fill(size_, 0, count, c); }
        string& append(initializer_list<char> letters) { return append(letters.begin(), letters.size()); }
        template <class It>
            requires __iterates<It>
        string& append(It first, It last) {
            for (; first != last; ++first) {
                push_back(*first);
            }
            return *this;
        }
        string& operator+=(const string& text) { return put(size_, 0, text.all()); }
        string& operator+=(const char* text) { return put(size_, 0, text); }
        string& operator+=(char c) {
            push_back(c);
            return *this;
        }
        template <class T>
            requires __text_like<T>
        string& operator+=(const T& text) {
            return put(size_, 0, text);
        }

        string& assign(__chars text) { return put(0, size_, text); }
        string& assign(const char* text, int count) { return put(0, size_, __chars(text, count)); }
        string& assign(const string& text, int position, int count = npos) {
            return put(0, size_, text.part(position, count));
        }
        string& assign(int count, char c) { return fill(0, size_, count, c); }
        template <class It>
            requires __iterates<It>
        string& assign(It first, It last) {
            return *this = string(first, last);
        }

        string& insert(int position, __chars text) { return put(position, piece(position, 0), text); }
        string& insert(int position, const char* text, int count) { return insert(position, __chars(text, count)); }
        string& insert(int position, int count, char c) { return fill(position, piece(position, 0), count, c); }
        char* insert(const char* position, char c) { return insert(position, 1, c); }
        char* insert(const char* position, int count, char c) {
            const int at = position - data_;
            fill(at, 0, count, c);
            return data_ + at;
        }
        template <class It>
            requires __iterates<It>
        char* insert(const char* position, It first, It last) {
            const int at = position - data_;
            const string text(first, last);
            put(at, 0, text.all());
            return data_ + at;
        }

        string& erase(int position = 0, int count = npos) {
            return put(position, piece(position, count), __chars(data_, 0));
        }
        char* erase(const char* position) { return erase(position, position + 1); }
        char* erase(const char* first, const char* last) {
            const int at = first - data_;
            __cppi_check_index(at, size_ + 1);
            put(at, last - first, __chars(data_, 0));
            return data_ + at;
        }

        string& replace(int position, int count, __chars text) { return put(position, piece(position, count), text); }
        string& replace(int position, int count, const char* text, int length) {
            return replace(position, count, __chars(text, length));
        }
        string& replace(int position, int count, int times, char c) {
            return fill(position, piece(position, count), times, c);
        }
        string& replace(const char* first, const char* last, __chars text) {
            return put(first - data_, last - first, text);
        }

        string substr(int position = 0, int count = npos) const { return string(*this, position, count); }

        int compare(__chars text) const { return all().compare(text); }
        int compare(int position, int count, __chars text) const { return part(position, count).compare(text); }
        int compare(int position, int count, const string& text, int from, int length = npos) const {
            return compare(position, count, text.part(from, length));
        }
        bool starts_with(__chars text) const { return all().has_at(0, text); }
        bool starts_with(char c) const { return size_ > 0 && data_[0] == c; }
        bool ends_with(__chars text) const { return all().has_at(size_ - text.size, text); }
        bool ends_with(char c) const { return size_ > 0 && data_[size_ - 1] == c; }
        bool contains(__chars text) const { return all().find(text, 0) >= 0; }
        bool contains(char c) const { return all().has(c); }

        int find(char c, int from = 0) const { return all().find(__chars(&c, 1), from); }
        int find(__chars text, int from = 0) const { return all().find(text, from); }
        int find(const char* text, int from, int count) const { return all().find(__chars(text, count), from); }
        int rfind(char c, int from = npos) const { return all().rfind(__chars(&c, 1), from); }
        int rfind(__chars text, int from = npos) const { return all().rfind(text, from); }
        int find_first_of(char c, int from = 0) const { return find(c, from); }
        int find_first_of(__chars letters, int from = 0) const { return all().find_any(letters, from, true); }
        int find_first_not_of(char c, int from = 0) const { return all().find_any(__chars(&c, 1), from, false); }
        int find_first_not_of(__chars letters, int from = 0) const { return all().find_any(letters, from, false); }
        int find_last_of(char c, int from = npos) const { return rfind(c, from); }
        int find_last_of(__chars letters, int from = npos) const { return all().rfind_any(letters, from, true); }
        int find_last_not_of(char c, int from = npos) const { return all().rfind_any(__chars(&c, 1), from, false); }
        int find_last_not_of(__chars letters, int from = npos) const { return all().rfind_any(letters, from, false); }

    private:
        __chars all() const { return __chars(data_, size_); }
        // `count` letters from `position` on, or those that there are. Throws std::out_of_range if it is past the end.
        __chars part(int position, int count) const {
            count = piece(position, count);
            return __chars(data_ + position, count);
        }
        char& at_end(int i) const {
            __cppi_check_index(i, size_);
            return data_[i];
        }
        int piece(int position, int count) const;  // defined after std::out_of_range
        // Another string has the letters now.
        void release() {
            data_ = 0;
            size_ = 0;
            capacity_ = 0;
        }
        // The size of the storage for `count` letters: it grows by more than what is asked.
        int room_for(int count) const {
            if (count < 15) {
                return 15;
            }
            return count < capacity_ * 2 ? capacity_ * 2 : count;
        }
        void grow(int count) {
            const int capacity = room_for(count);
            char* bigger = new char[capacity + 1];
            __cppi_copy_chars(bigger, data_, size_);
            bigger[size_] = 0;
            delete[] data_;
            data_ = bigger;
            capacity_ = capacity;
        }
        // Puts `text` in the place of the `length` letters at `position`.
        string& put(int position, int length, __chars text) {
            const int count = text.size;
            const int size = size_ - length + count;
            const int rest = position + length;
            if (size == 0 && data_ == 0) {
                return *this;
            }
            if (size > capacity_ || (count > 0 && text.data >= data_ && text.data <= data_ + size_)) {
                // `text` may be a piece of this string: it goes before the old storage does.
                const int capacity = room_for(size);
                char* storage = new char[capacity + 1];
                __cppi_copy_chars(storage, data_, position);
                __cppi_copy_chars(storage + position, text.data, count);
                __cppi_copy_chars(storage + position + count, data_ + rest, size_ - rest);
                delete[] data_;
                data_ = storage;
                capacity_ = capacity;
            } else {
                __cppi_copy_chars(data_ + position + count, data_ + rest, size_ - rest);
                __cppi_copy_chars(data_ + position, text.data, count);
            }
            size_ = size;
            data_[size_] = 0;
            return *this;
        }
        // The same with `count` times the letter `c`.
        string& fill(int position, int length, int count, char c) {
            reserve(size_ - length + count);
            const int rest = position + length;
            __cppi_copy_chars(data_ + position + count, data_ + rest, size_ - rest);
            for (int i = 0; i < count; ++i) {
                data_[position + i] = c;
            }
            size_ += count - length;
            if (data_ != 0) {
                data_[size_] = 0;
            }
            return *this;
        }

        char* data_;
        int size_;
        int capacity_;
    };

    string operator+(const string& a, const string& b) {
        string out;
        out.reserve(a.size() + b.size());
        out += a;
        out += b;
        return out;
    }
    string operator+(const string& a, char c) {
        string out = a;
        out += c;
        return out;
    }
    string operator+(char c, const string& a) {
        string out(1, c);
        out += a;
        return out;
    }
    bool operator==(const string& a, const string& b) {
        return a.size() == b.size() && a.compare(b) == 0;
    }
    bool operator==(const string& a, const char* b) {
        return a.compare(b) == 0;
    }
    bool operator==(const char* a, const string& b) {
        return b.compare(a) == 0;
    }
    bool operator!=(const string& a, const string& b) {
        return !(a == b);
    }
    bool operator!=(const string& a, const char* b) {
        return !(a == b);
    }
    bool operator!=(const char* a, const string& b) {
        return !(a == b);
    }
    bool operator<(const string& a, const string& b) {
        return a.compare(b) < 0;
    }
    bool operator>(const string& a, const string& b) {
        return b < a;
    }
    bool operator<=(const string& a, const string& b) {
        return !(b < a);
    }
    bool operator>=(const string& a, const string& b) {
        return !(a < b);
    }
    strong_ordering operator<=>(const string& a, const string& b) {
        return __cppi_three_way(a.compare(b), 0);
    }
    ostream& operator<<(ostream& os, const string& s) {
        return os << s.c_str();
    }

    // The digits of a number, from the last one: `end` is where they end, and the result where they begin.
    char* __digits(unsigned long value, int base, bool upper, char* end) {
        do {
            const int digit = static_cast<int>(value % base);
            --end;
            *end = static_cast<char>(digit < 10 ? '0' + digit : (upper ? 'A' : 'a') + digit - 10);
            value /= base;
        } while (value != 0);
        return end;
    }
    string to_string(unsigned long value) {
        char digits[20];
        char* begin = __digits(value, 10, false, digits + 20);
        return string(begin, static_cast<int>(digits + 20 - begin));
    }
    string to_string(long value) {
        return value < 0 ? '-' + to_string(0UL - static_cast<unsigned long>(value))
                         : to_string(static_cast<unsigned long>(value));
    }
    string to_string(int value) {
        return to_string(static_cast<long>(value));
    }
    string to_string(unsigned int value) {
        return to_string(static_cast<unsigned long>(value));
    }
    string to_string(double value) {
        char text[400];
        return string(text, __cppi_format_double(text, value, 6, 'f'));
    }

    // A pointer is written as the number of its object.
    ostream& operator<<(ostream& os, const void* object) {
        char text[20];
        char* const end = text + 20;
        char* begin = __digits(__cppi_address(object), 16, false, end);
        if (object != 0) {
            *--begin = 'x';
            *--begin = '0';
        }
        return os << string(begin, end - begin);
    }
    ostream& operator<<(ostream& os, nullptr_t) {
        return os << "nullptr";
    }

    // --- Exceptions -------------------------------------------------------------------------

    class exception {
    public:
        exception() : __text("std::exception") {}
        exception(const char* message) : __text(message) {}
        exception(const string& message) : __text(message) {}
        virtual ~exception() {}
        virtual const char* what() const { return __text.c_str(); }
        string __text;  // read by the interpreter to explain an uncaught exception
    };
    class logic_error : public exception {
    public:
        explicit logic_error(const char* message) : exception(message) {}
        explicit logic_error(const string& message) : exception(message) {}
    };
    class runtime_error : public exception {
    public:
        explicit runtime_error(const char* message) : exception(message) {}
        explicit runtime_error(const string& message) : exception(message) {}
    };
    class out_of_range : public logic_error {
    public:
        explicit out_of_range(const char* message) : logic_error(message) {}
        explicit out_of_range(const string& message) : logic_error(message) {}
    };
    class invalid_argument : public logic_error {
    public:
        explicit invalid_argument(const char* message) : logic_error(message) {}
        explicit invalid_argument(const string& message) : logic_error(message) {}
    };
    class length_error : public logic_error {
    public:
        explicit length_error(const char* message) : logic_error(message) {}
        explicit length_error(const string& message) : logic_error(message) {}
    };
    class overflow_error : public runtime_error {
    public:
        explicit overflow_error(const char* message) : runtime_error(message) {}
        explicit overflow_error(const string& message) : runtime_error(message) {}
    };
    class bad_cast : public exception {
    public:
        bad_cast() : exception("std::bad_cast") {}
    };
    // `dynamic_cast<T&>(x)` is *__cast_result(dynamic_cast<T*>(&x)).
    template <class T>
    T* __cast_result(T* found) {
        if (found == nullptr) {
            throw bad_cast();
        }
        return found;
    }

    // --- Literals (C++14): "text"s ------------------------------------------------------
    namespace literals {
    namespace string_literals {
    string operator""s(const char* text, size_t size) {
        return string(text, static_cast<int>(size));
    }
    }  // namespace string_literals
    using namespace string_literals;
    }  // namespace literals
    using namespace literals;

    char& string::at(int i) {
        if (i < 0 || i >= size_) {
            throw out_of_range("string::at: index out of range");
        }
        return data_[i];
    }
    const char& string::at(int i) const {
        if (i < 0 || i >= size_) {
            throw out_of_range("string::at: index out of range");
        }
        return data_[i];
    }
    int string::piece(int position, int count) const {
        if (position < 0 || position > size_) {
            throw out_of_range("string: position out of range");
        }
        return count < 0 || count > size_ - position ? size_ - position : count;
    }

    // --- std::vector ------------------------------------------------------------------

    template <class T>
    class vector {
    public:
        typedef T value_type;
        typedef T& reference;
        typedef const T& const_reference;
        typedef T* iterator;
        typedef const T* const_iterator;
        typedef std::reverse_iterator<T*> reverse_iterator;
        typedef std::reverse_iterator<const T*> const_reverse_iterator;
        typedef int size_type;
        typedef void __container;

        // The storage holds capacity_ slots; only the first size_ are
        // constructed (__cppi_construct), and each is destroyed when removed
        // (__cppi_destroy), as in a real std::vector.
        vector() : data_(0), size_(0), capacity_(0) {}
        explicit vector(int n) : data_(0), size_(0), capacity_(0) { resize(n); }
        vector(int n, const T& value) : data_(0), size_(0), capacity_(0) { resize(n, value); }
        vector(initializer_list<T> list) : data_(0), size_(0), capacity_(0) { take(list.begin(), list.end()); }
        template <class It>
            requires __iterates<It>
        vector(It first, It last) : data_(0), size_(0), capacity_(0) {
            take(first, last);
        }
        vector(const vector<T>& other) : data_(0), size_(0), capacity_(0) { take(other.begin(), other.end()); }
        vector(vector<T>&& other) : data_(other.data_), size_(other.size_), capacity_(other.capacity_) { other.release(); }
        ~vector() {
            clear();
            __cppi_deallocate(data_);
        }

        vector<T>& operator=(const vector<T>& other) {
            if (this != &other) {
                clear();
                take(other.begin(), other.end());
            }
            return *this;
        }
        vector<T>& operator=(vector<T>&& other) {
            if (this != &other) {
                clear();
                __cppi_deallocate(data_);
                data_ = other.data_;
                size_ = other.size_;
                capacity_ = other.capacity_;
                other.release();
            }
            return *this;
        }
        vector<T>& operator=(initializer_list<T> list) {
            clear();
            take(list.begin(), list.end());
            return *this;
        }
        void assign(int n, const T& value) { *this = vector<T>(n, value); }
        void assign(initializer_list<T> list) { *this = list; }
        template <class It>
            requires __iterates<It>
        void assign(It first, It last) {
            *this = vector<T>(first, last);
        }

        int size() const { return size_; }
        int max_size() const { return 2147483647; }
        bool empty() const { return size_ == 0; }
        int capacity() const { return capacity_; }

        T& operator[](int i) {
            __cppi_check_index(i, size_);
            return data_[i];
        }
        const T& operator[](int i) const {
            __cppi_check_index(i, size_);
            return data_[i];
        }
        T& at(int i) {
            if (i < 0 || i >= size_) {
                throw out_of_range("vector::at: index out of range");
            }
            return data_[i];
        }
        const T& at(int i) const {
            if (i < 0 || i >= size_) {
                throw out_of_range("vector::at: index out of range");
            }
            return data_[i];
        }
        T& front() {
            __cppi_check_index(0, size_);
            return data_[0];
        }
        const T& front() const {
            __cppi_check_index(0, size_);
            return data_[0];
        }
        T& back() {
            __cppi_check_index(size_ - 1, size_);
            return data_[size_ - 1];
        }
        const T& back() const {
            __cppi_check_index(size_ - 1, size_);
            return data_[size_ - 1];
        }
        T* data() { return data_; }
        const T* data() const { return data_; }

        T* begin() { return data_; }
        T* end() { return data_ + size_; }
        const T* begin() const { return data_; }
        const T* end() const { return data_ + size_; }
        const T* cbegin() const { return data_; }
        const T* cend() const { return data_ + size_; }
        reverse_iterator rbegin() { return reverse_iterator(end()); }
        reverse_iterator rend() { return reverse_iterator(begin()); }
        const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }
        const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }
        const_reverse_iterator crbegin() const { return rbegin(); }
        const_reverse_iterator crend() const { return rend(); }

        void push_back(const T& value) {
            if (size_ < capacity_) {
                __cppi_construct(data_ + size_, value);
            } else {
                // `value` may be one of the elements: copy it before the old storage goes.
                T* bigger = __cppi_allocate<T>(capacity_ == 0 ? 4 : capacity_ * 2);
                __cppi_construct(bigger + size_, value);
                relocate(bigger, capacity_ == 0 ? 4 : capacity_ * 2);
            }
            ++size_;
        }
        void push_back(T&& value) {
            T* storage = room();
            __cppi_construct_moved(storage + size_, value);
            settle(storage);
        }
        template <class... Args>
        T& emplace_back(Args&&... args) {
            T* storage = room();
            __cppi_construct(storage + size_, std::forward<Args>(args)...);
            settle(storage);
            return data_[size_ - 1];
        }
        void pop_back() {
            __cppi_check_index(size_ - 1, size_);
            --size_;
            __cppi_destroy(data_ + size_);
        }
        void clear() { shrink(0); }
        void resize(int n) {
            shrink(n);
            reserve(n);
            for (; size_ < n; ++size_) {
                __cppi_construct(data_ + size_);  // value-initialized: T()
            }
        }
        void resize(int n, const T& value) {
            shrink(n);
            reserve(n);
            for (; size_ < n; ++size_) {
                __cppi_construct(data_ + size_, value);
            }
        }
        void reserve(int n) {
            if (n > capacity_) {
                relocate(__cppi_allocate<T>(n), n);
            }
        }
        void shrink_to_fit() {
            if (size_ < capacity_) {
                relocate(size_ == 0 ? 0 : __cppi_allocate<T>(size_), size_);
            }
        }
        void swap(vector<T>& other) { std::swap(*this, other); }

        template <class... Args>
        T* emplace(const T* position, Args&&... args) {
            const int index = position - data_;
            __cppi_check_index(index, size_ + 1);
            if (index == size_) {
                emplace_back(std::forward<Args>(args)...);
                return data_ + index;
            }
            T value(std::forward<Args>(args)...);  // it may be made from the elements that move
            emplace_back(std::move(data_[size_ - 1]));
            for (int i = size_ - 2; i > index; --i) {
                data_[i] = std::move(data_[i - 1]);
            }
            data_[index] = std::move(value);
            return data_ + index;
        }
        T* insert(const T* position, const T& value) { return emplace(position, value); }
        T* insert(const T* position, T&& value) { return emplace(position, std::move(value)); }
        T* insert(const T* position, int n, const T& value) { return put(position, vector<T>(n, value)); }
        T* insert(const T* position, initializer_list<T> list) { return put(position, vector<T>(list)); }
        template <class It>
            requires __iterates<It>
        T* insert(const T* position, It first, It last) {
            return put(position, vector<T>(first, last));
        }

        T* erase(const T* position) {
            __cppi_check_index(position - data_, size_);
            return erase(position, position + 1);
        }
        T* erase(const T* first, const T* last) {
            const int index = first - data_;
            const int count = last - first;
            __cppi_check_index(index, size_ + 1);
            if (count > 0) {
                for (int i = index; i + count < size_; ++i) {
                    data_[i] = std::move(data_[i + count]);
                }
                shrink(size_ - count);
            }
            return data_ + index;
        }

    private:
        // The storage where one more element fits: the current one, or a bigger one that
        // takes the others in settle(), once the new one is built (it may be made from them).
        T* room() const { return size_ < capacity_ ? data_ : __cppi_allocate<T>(capacity_ == 0 ? 4 : capacity_ * 2); }
        void settle(T* storage) {
            if (storage != data_) {
                relocate(storage, capacity_ == 0 ? 4 : capacity_ * 2);
            }
            ++size_;
        }
        // Another vector has the elements now.
        void release() {
            data_ = 0;
            size_ = 0;
            capacity_ = 0;
        }
        // Appends copies of the elements from `first` to `last` (the vector is empty).
        template <class It>
        void take(It first, It last) {
            if constexpr (requires { last - first; }) {
                reserve(last - first);
            }
            for (; first != last; ++first) {
                emplace_back(*first);
            }
        }
        // Moves the elements of `others` to `position`.
        T* put(const T* position, vector<T> others) {
            const int index = position - data_;
            const int old = size_;
            __cppi_check_index(index, size_ + 1);
            reserve(size_ + others.size_);
            for (int i = 0; i < others.size_; ++i) {
                emplace_back(std::move(others.data_[i]));
            }
            // They are at the end: turning both pieces around, and then everything, swaps them.
            turn(index, old);
            turn(old, size_);
            turn(index, size_);
            return data_ + index;
        }
        void turn(int first, int last) {
            for (--last; first < last; ++first, --last) {
                std::swap(data_[first], data_[last]);
            }
        }
        // Moves the elements into `bigger` (n slots) and frees the old storage.
        void relocate(T* bigger, int n) {
            for (int i = 0; i < size_; ++i) {
                __cppi_construct_moved(bigger + i, data_[i]);
                __cppi_destroy(data_ + i);
            }
            __cppi_deallocate(data_);
            data_ = bigger;
            capacity_ = n;
        }
        // Destroys the elements from n on.
        void shrink(int n) {
            for (int i = n; i < size_; ++i) {
                __cppi_destroy(data_ + i);
            }
            if (n < size_) {
                size_ = n;
            }
        }

        T* data_;
        int size_;
        int capacity_;
    };

    template <class It>
        requires __iterates<It>
    vector(It, It) -> vector<__element<It>>;

    // The type calling an F with an A returns: the compiler computes it (there is no decltype).
    template <class F, class A>
    struct __call_result;

    // __underlying<E> names the type of the values of an enum.
    template <class E>
    struct __underlying;
    template <class E>
    using underlying_type_t = __underlying<E>;
    template <class E>
    struct underlying_type {
        using type = __underlying<E>;
    };

    template <class E>
    __underlying<E> to_underlying(E e) {
        return static_cast<__underlying<E>>(e);
    }
    }  // namespace std
)cpp";

}  // namespace

std::string_view Prelude::source() noexcept {
    return kSource;
}

}  // namespace cppi::library
