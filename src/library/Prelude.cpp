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
    namespace std {

    using size_t = unsigned long;

    // --- Output -------------------------------------------------------------------

    struct ostream {};
    struct __endl_t {};
    ostream cout;
    __endl_t endl;

    ostream& operator<<(ostream& os, int v) {
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, long v) {
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, unsigned int v) {
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, unsigned long v) {
        __cppi_write_ulong(v);
        return os;
    }
    ostream& operator<<(ostream& os, short v) {
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, unsigned short v) {
        __cppi_write_long(v);
        return os;
    }
    ostream& operator<<(ostream& os, unsigned char v) {
        __cppi_write_char(static_cast<char>(v));
        return os;
    }
    ostream& operator<<(ostream& os, double v) {
        __cppi_write_double(v);
        return os;
    }
    ostream& operator<<(ostream& os, char v) {
        __cppi_write_char(v);
        return os;
    }
    ostream& operator<<(ostream& os, bool v) {
        __cppi_write_long(v ? 1 : 0);
        return os;
    }
    ostream& operator<<(ostream& os, const char* s) {
        __cppi_write_string(s);
        return os;
    }
    ostream& operator<<(ostream& os, __endl_t) {
        __cppi_write_char('\n');
        return os;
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
    T min(T a, T b) {
        return b < a ? b : a;
    }
    template <class T>
    T max(T a, T b) {
        return a < b ? b : a;
    }
    template <class T>
    void swap(T& a, T& b) {
        T t = std::move(a);
        a = std::move(b);
        b = std::move(t);
    }
    int abs(int x) {
        return x < 0 ? -x : x;
    }
    long abs(long x) {
        return x < 0 ? -x : x;
    }
    double abs(double x) {
        return x < 0 ? -x : x;
    }

    template <class A, class B>
    struct pair {
        typedef A first_type;
        typedef B second_type;

        A first;
        B second;
        pair() : first(), second() {}
        pair(const A& a, const B& b) : first(a), second(b) {}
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

    // --- Function objects (<functional>) ------------------------------------------------

    template <class T>
    struct less {
        bool operator()(const T& a, const T& b) const { return a < b; }
    };
    template <class T>
    struct greater {
        bool operator()(const T& a, const T& b) const { return a > b; }
    };
    template <class T>
    struct equal_to {
        bool operator()(const T& a, const T& b) const { return a == b; }
    };

    // --- std::string -------------------------------------------------------------------

    class string {
    public:
        typedef char value_type;
        typedef char* iterator;
        typedef const char* const_iterator;
        typedef int size_type;

        string() : data_(0), size_(0), capacity_(0) { reserve(1); }
        string(const char* text) : data_(0), size_(0), capacity_(0) {
            reserve(1);
            for (int i = 0; text[i] != 0; ++i) {
                push_back(text[i]);
            }
        }
        string(int n, char c) : data_(0), size_(0), capacity_(0) {
            reserve(n + 1);
            for (int i = 0; i < n; ++i) {
                push_back(c);
            }
        }
        string(const string& other) : data_(0), size_(0), capacity_(0) {
            reserve(other.size_ + 1);
            for (int i = 0; i < other.size_; ++i) {
                push_back(other.data_[i]);
            }
        }
        ~string() { delete[] data_; }
        string& operator=(const string& other) {
            if (this != &other) {
                size_ = 0;
                data_[0] = 0;
                for (int i = 0; i < other.size_; ++i) {
                    push_back(other.data_[i]);
                }
            }
            return *this;
        }

        int size() const { return size_; }
        int length() const { return size_; }
        bool empty() const { return size_ == 0; }
        const char* c_str() const { return data_; }

        char& operator[](int i) {
            __cppi_check_index(i, size_);
            return data_[i];
        }
        const char& operator[](int i) const {
            __cppi_check_index(i, size_);
            return data_[i];
        }
        char& at(int i);  // defined after std::out_of_range
        char* begin() { return data_; }
        char* end() { return data_ + size_; }
        const char* begin() const { return data_; }
        const char* end() const { return data_ + size_; }

        void push_back(char c) {
            reserve(size_ + 2);
            data_[size_] = c;
            ++size_;
            data_[size_] = 0;
        }
        void pop_back() {
            __cppi_check_index(size_ - 1, size_);
            --size_;
            data_[size_] = 0;
        }
        void clear() {
            size_ = 0;
            data_[0] = 0;
        }
        string& operator+=(const string& other) {
            for (int i = 0; i < other.size_; ++i) {
                push_back(other.data_[i]);
            }
            return *this;
        }
        string& operator+=(char c) {
            push_back(c);
            return *this;
        }
        string substr(int position, int length) const {
            string out;
            for (int i = position; i < size_ && i < position + length; ++i) {
                out.push_back(data_[i]);
            }
            return out;
        }
        string substr(int position) const { return substr(position, size_ - position); }
        int find(char c) const {
            for (int i = 0; i < size_; ++i) {
                if (data_[i] == c) {
                    return i;
                }
            }
            return -1;
        }

    private:
        void reserve(int n) {
            if (n <= capacity_) {
                return;
            }
            int wanted = capacity_ == 0 ? 8 : capacity_ * 2;
            if (wanted < n) {
                wanted = n;
            }
            char* bigger = new char[wanted];
            for (int i = 0; i < size_; ++i) {
                bigger[i] = data_[i];
            }
            bigger[size_] = 0;
            delete[] data_;
            data_ = bigger;
            capacity_ = wanted;
        }

        char* data_;
        int size_;
        int capacity_;
    };

    string operator+(const string& a, const string& b) {
        string out = a;
        out += b;
        return out;
    }
    string operator+(const string& a, char c) {
        string out = a;
        out += c;
        return out;
    }
    bool operator==(const string& a, const string& b) {
        if (a.size() != b.size()) {
            return false;
        }
        for (int i = 0; i < a.size(); ++i) {
            if (a[i] != b[i]) {
                return false;
            }
        }
        return true;
    }
    bool operator!=(const string& a, const string& b) {
        return !(a == b);
    }
    bool operator<(const string& a, const string& b) {
        for (int i = 0; i < a.size() && i < b.size(); ++i) {
            if (a[i] != b[i]) {
                return a[i] < b[i];
            }
        }
        return a.size() < b.size();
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
    ostream& operator<<(ostream& os, const string& s) {
        __cppi_write_string(s.c_str());
        return os;
    }

    string to_string(long value) {
        if (value == 0) {
            return string(1, '0');
        }
        bool negative = value < 0;
        string digits;
        while (value != 0) {
            long digit = value % 10;
            if (digit < 0) {
                digit = -digit;
            }
            digits.push_back(static_cast<char>('0' + digit));
            value = value / 10;
        }
        string out;
        if (negative) {
            out.push_back('-');
        }
        for (int i = digits.size() - 1; i >= 0; --i) {
            out.push_back(digits[i]);
        }
        return out;
    }
    string to_string(int value) {
        return to_string(static_cast<long>(value));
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
        string out;
        for (size_t i = 0; i < size; ++i) {
            out.push_back(text[i]);
        }
        return out;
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

    // --- std::vector ------------------------------------------------------------------

    template <class T>
    class vector {
    public:
        typedef T value_type;
        typedef T* iterator;
        typedef const T* const_iterator;
        typedef int size_type;

        // The storage holds capacity_ slots; only the first size_ are
        // constructed (__cppi_construct), and each is destroyed when removed
        // (__cppi_destroy), as in a real std::vector.
        vector() : data_(0), size_(0), capacity_(0) {}
        vector(int n) : data_(0), size_(0), capacity_(0) { resize(n); }
        vector(int n, const T& value) : data_(0), size_(0), capacity_(0) { resize(n, value); }
        vector(initializer_list<T> list) : data_(0), size_(0), capacity_(0) { assign_list(list); }
        vector(const vector<T>& other) : data_(0), size_(0), capacity_(0) {
            reserve(other.size_);
            for (int i = 0; i < other.size_; ++i) {
                __cppi_construct(data_ + i, other.data_[i]);
                ++size_;
            }
        }
        vector(vector<T>&& other) : data_(other.data_), size_(other.size_), capacity_(other.capacity_) { other.release(); }
        ~vector() {
            clear();
            __cppi_deallocate(data_);
        }
        vector<T>& operator=(const vector<T>& other) {
            if (this != &other) {
                clear();
                reserve(other.size_);
                for (int i = 0; i < other.size_; ++i) {
                    __cppi_construct(data_ + i, other.data_[i]);
                    ++size_;
                }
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
            assign_list(list);
            return *this;
        }

        int size() const { return size_; }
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

        T* begin() { return data_; }
        T* end() { return data_ + size_; }
        const T* begin() const { return data_; }
        const T* end() const { return data_ + size_; }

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
        T& emplace_back() {
            T* storage = room();
            __cppi_construct(storage + size_);
            settle(storage);
            return data_[size_ - 1];
        }
        template <class A>
        T& emplace_back(A&& a) {
            T* storage = room();
            __cppi_construct(storage + size_, std::forward<A>(a));
            settle(storage);
            return data_[size_ - 1];
        }
        template <class A, class B>
        T& emplace_back(A&& a, B&& b) {
            T* storage = room();
            __cppi_construct(storage + size_, std::forward<A>(a), std::forward<B>(b));
            settle(storage);
            return data_[size_ - 1];
        }
        template <class A, class B, class C>
        T& emplace_back(A&& a, B&& b, C&& c) {
            T* storage = room();
            __cppi_construct(storage + size_, std::forward<A>(a), std::forward<B>(b), std::forward<C>(c));
            settle(storage);
            return data_[size_ - 1];
        }
        template <class A, class B, class C, class D>
        T& emplace_back(A&& a, B&& b, C&& c, D&& d) {
            T* storage = room();
            __cppi_construct(storage + size_, std::forward<A>(a), std::forward<B>(b), std::forward<C>(c),
                             std::forward<D>(d));
            settle(storage);
            return data_[size_ - 1];
        }
        template <class A, class B, class C, class D, class E>
        T& emplace_back(A&& a, B&& b, C&& c, D&& d, E&& e) {
            T* storage = room();
            __cppi_construct(storage + size_, std::forward<A>(a), std::forward<B>(b), std::forward<C>(c),
                             std::forward<D>(d), std::forward<E>(e));
            settle(storage);
            return data_[size_ - 1];
        }
        template <class A, class B, class C, class D, class E, class F>
        T& emplace_back(A&& a, B&& b, C&& c, D&& d, E&& e, F&& f) {
            T* storage = room();
            __cppi_construct(storage + size_, std::forward<A>(a), std::forward<B>(b), std::forward<C>(c),
                             std::forward<D>(d), std::forward<E>(e), std::forward<F>(f));
            settle(storage);
            return data_[size_ - 1];
        }
        void pop_back() {
            __cppi_check_index(size_ - 1, size_);
            --size_;
            __cppi_destroy(data_ + size_);
        }
        void clear() {
            for (int i = 0; i < size_; ++i) {
                __cppi_destroy(data_ + i);
            }
            size_ = 0;
        }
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
        T* insert(T* position, const T& value) {
            int index = position - data_;
            push_back(value);
            for (int i = size_ - 1; i > index; --i) {  // rotate the new element into place
                swap(data_[i], data_[i - 1]);
            }
            return data_ + index;
        }
        T* erase(T* position) {
            int index = position - data_;
            __cppi_check_index(index, size_);
            for (int i = index; i + 1 < size_; ++i) {
                data_[i] = std::move(data_[i + 1]);
            }
            --size_;
            __cppi_destroy(data_ + size_);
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
        // Appends the elements of `list` (the vector is empty).
        void assign_list(initializer_list<T> list) {
            reserve(list.size());
            for (const T* p = list.begin(); p != list.end(); ++p) {
                __cppi_construct(data_ + size_, *p);
                ++size_;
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

    // The type calling an F with an A returns: the compiler computes it (there is no decltype).
    template <class F, class A>
    struct __call_result;

    template <class T>
    T&& declval();  // only for what is not run: decltype(declval<T>().size())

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
