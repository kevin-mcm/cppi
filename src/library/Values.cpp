/// @file Values.cpp
/// @brief The part of the library about objects that hold others: std::tuple, std::optional, std::variant....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "apply",
    "bad_expected_access",
    "bad_optional_access",
    "bad_variant_access",
    "expected",
    "get",
    "get_if",
    "holds_alternative",
    "ignore",
    "make_optional",
    "make_tuple",
    "monostate",
    "nullopt",
    "nullopt_t",
    "optional",
    "tie",
    "tuple",
    "unexpected",
    "variant",
    "visit",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::tuple (C++11): up to four elements -------------------------------------------
    // Unused elements are __tuple_none. std::get<I>(t) and structured bindings
    // are handled by the compiler (the type of get<I> depends on I).
    struct __tuple_none {};
    bool operator==(const __tuple_none&, const __tuple_none&) { return true; }
    bool operator<(const __tuple_none&, const __tuple_none&) { return false; }
    strong_ordering operator<=>(const __tuple_none&, const __tuple_none&) { return strong_ordering{0}; }

    template <class A, class B = __tuple_none, class C = __tuple_none, class D = __tuple_none>
    struct tuple {
        A __0;
        B __1;
        C __2;
        D __3;
        tuple() : __0(), __1(), __2(), __3() {}
        tuple(const A& a) : __0(a), __1(), __2(), __3() {}
        tuple(const A& a, const B& b) : __0(a), __1(b), __2(), __3() {}
        tuple(const A& a, const B& b, const C& c) : __0(a), __1(b), __2(c), __3() {}
        tuple(const A& a, const B& b, const C& c, const D& d) : __0(a), __1(b), __2(c), __3(d) {}
        // From another one: std::tie(a, b) = two_values();
        template <class E, class F, class G, class H>
        tuple& operator=(const tuple<E, F, G, H>& other) {
            __0 = other.__0;
            __1 = other.__1;
            __2 = other.__2;
            __3 = other.__3;
            return *this;
        }
        template <class E, class F>
        tuple& operator=(const pair<E, F>& other) {
            __0 = other.first;
            __1 = other.second;
            return *this;
        }
    };
    template <class A>
    tuple<A> make_tuple(A a) {
        return tuple<A>(a);
    }
    template <class A, class B>
    tuple<A, B> make_tuple(A a, B b) {
        return tuple<A, B>(a, b);
    }
    template <class A, class B, class C>
    tuple<A, B, C> make_tuple(A a, B b, C c) {
        return tuple<A, B, C>(a, b, c);
    }
    template <class A, class B, class C, class D>
    tuple<A, B, C, D> make_tuple(A a, B b, C c, D d) {
        return tuple<A, B, C, D>(a, b, c, d);
    }
    // The variables themselves, to give them values or to compare them.
    template <class A>
    tuple<A&> tie(A& a) {
        return tuple<A&>(a);
    }
    template <class A, class B>
    tuple<A&, B&> tie(A& a, B& b) {
        return tuple<A&, B&>(a, b);
    }
    template <class A, class B, class C>
    tuple<A&, B&, C&> tie(A& a, B& b, C& c) {
        return tuple<A&, B&, C&>(a, b, c);
    }
    template <class A, class B, class C, class D>
    tuple<A&, B&, C&, D&> tie(A& a, B& b, C& c, D& d) {
        return tuple<A&, B&, C&, D&>(a, b, c, d);
    }
    // std::tie(a, std::ignore) = two_values();
    struct __ignored {
        template <class T>
        __ignored& operator=(const T&) {
            return *this;
        }
    };
    __ignored ignore;

    template <class A, class B, class C, class D, class E, class F, class G, class H>
    bool operator==(const tuple<A, B, C, D>& x, const tuple<E, F, G, H>& y) {
        return x.__0 == y.__0 && x.__1 == y.__1 && x.__2 == y.__2 && x.__3 == y.__3;
    }
    template <class A, class B, class C, class D, class E, class F, class G, class H>
    bool operator!=(const tuple<A, B, C, D>& x, const tuple<E, F, G, H>& y) {
        return !(x == y);
    }
    template <class A, class B, class C, class D, class E, class F, class G, class H>
    bool operator<(const tuple<A, B, C, D>& x, const tuple<E, F, G, H>& y) {
        if (x.__0 < y.__0) return true;
        if (y.__0 < x.__0) return false;
        if (x.__1 < y.__1) return true;
        if (y.__1 < x.__1) return false;
        if (x.__2 < y.__2) return true;
        if (y.__2 < x.__2) return false;
        return x.__3 < y.__3;
    }
    template <class A, class B, class C, class D, class E, class F, class G, class H>
    bool operator>(const tuple<A, B, C, D>& x, const tuple<E, F, G, H>& y) {
        return y < x;
    }
    template <class A, class B, class C, class D, class E, class F, class G, class H>
    bool operator<=(const tuple<A, B, C, D>& x, const tuple<E, F, G, H>& y) {
        return !(y < x);
    }
    template <class A, class B, class C, class D, class E, class F, class G, class H>
    bool operator>=(const tuple<A, B, C, D>& x, const tuple<E, F, G, H>& y) {
        return !(x < y);
    }
    template <class A, class B, class C, class D, class E, class F, class G, class H>
    auto operator<=>(const tuple<A, B, C, D>& x, const tuple<E, F, G, H>& y)
        -> decltype(__weaker(__weaker(__order(x.__0, y.__0), __order(x.__1, y.__1)),
                             __weaker(__order(x.__2, y.__2), __order(x.__3, y.__3)))) {
        auto first = __order(x.__0, y.__0);
        if (first != 0) {
            return first;
        }
        auto second = __order(x.__1, y.__1);
        if (second != 0) {
            return second;
        }
        auto third = __order(x.__2, y.__2);
        if (third != 0) {
            return third;
        }
        return __order(x.__3, y.__3);
    }

    // Calls `f` with the elements (C++17).
    template <class F, class A, class B, class C, class D>
    decltype(auto) apply(F f, const tuple<A, B, C, D>& t) {
        if constexpr (__cppi_is_same<B, __tuple_none>()) {
            return f(t.__0);
        } else if constexpr (__cppi_is_same<C, __tuple_none>()) {
            return f(t.__0, t.__1);
        } else if constexpr (__cppi_is_same<D, __tuple_none>()) {
            return f(t.__0, t.__1, t.__2);
        } else {
            return f(t.__0, t.__1, t.__2, t.__3);
        }
    }
    template <class F, class A, class B>
    decltype(auto) apply(F f, const pair<A, B>& p) {
        return f(p.first, p.second);
    }

    // --- std::optional (C++17) -------------------------------------------------------------

    class bad_optional_access : public exception {
    public:
        bad_optional_access() : exception("bad optional access") {}
    };
    struct nullopt_t {};
    nullopt_t nullopt;

    template <class T>
    class optional {
    public:
        using value_type = T;

        optional() : has_(false), value_() {}
        optional(nullopt_t) : has_(false), value_() {}
        optional(const T& value) : has_(true), value_(value) {}
        optional(T&& value) : has_(true), value_(std::move(value)) {}
        template <class U>
            requires(!__cppi_is_same<U, T>() && __cppi_is_convertible<const U&, T>())
        optional(const U& value) : has_(true), value_(value) {}
        bool has_value() const { return has_; }
        explicit operator bool() const { return has_; }
        T& value() {
            if (!has_) {
                throw bad_optional_access();
            }
            return value_;
        }
        const T& value() const {
            if (!has_) {
                throw bad_optional_access();
            }
            return value_;
        }
        T& operator*() {
            __cppi_bad_access(has_);
            return value_;
        }
        const T& operator*() const {
            __cppi_bad_access(has_);
            return value_;
        }
        T* operator->() {
            __cppi_bad_access(has_);
            return &value_;
        }
        const T* operator->() const {
            __cppi_bad_access(has_);
            return &value_;
        }
        T value_or(const T& fallback) const { return has_ ? value_ : fallback; }
        template <class... Args>
        T& emplace(Args&&... args) {
            value_ = T(std::forward<Args>(args)...);
            has_ = true;
            return value_;
        }
        void reset() {
            if (has_) {
                value_ = T();
            }
            has_ = false;
        }
        void swap(optional<T>& other) {
            std::swap(has_, other.has_);
            std::swap(value_, other.value_);
        }
        // C++23 monadic operations: f returns an optional (and_then, or_else) or a plain value (transform).
        template <class F>
        __call_result<F, T> and_then(F f) const {
            if (has_) {
                return f(value_);
            }
            return __call_result<F, T>();
        }
        template <class F>
        optional<__call_result<F, T>> transform(F f) const {
            if (has_) {
                return optional<__call_result<F, T>>(f(value_));
            }
            return optional<__call_result<F, T>>();
        }
        template <class F>
        optional<T> or_else(F f) const {
            if (has_) {
                return *this;
            }
            return f();
        }

    private:
        bool has_;
        T value_;
    };
    template <class T>
    optional<T> make_optional(T value) {
        return optional<T>(std::move(value));
    }
    // One without a value is equal to another, and goes before any other.
    template <class T, class U>
    bool operator==(const optional<T>& a, const optional<U>& b) {
        return a.has_value() == b.has_value() && (!a.has_value() || *a == *b);
    }
    template <class T, class U>
    bool operator!=(const optional<T>& a, const optional<U>& b) {
        return !(a == b);
    }
    template <class T, class U>
    bool operator<(const optional<T>& a, const optional<U>& b) {
        return b.has_value() && (!a.has_value() || *a < *b);
    }
    template <class T, class U>
    bool operator>(const optional<T>& a, const optional<U>& b) {
        return b < a;
    }
    template <class T, class U>
    bool operator<=(const optional<T>& a, const optional<U>& b) {
        return !(b < a);
    }
    template <class T, class U>
    bool operator>=(const optional<T>& a, const optional<U>& b) {
        return !(a < b);
    }
    template <class T>
    bool operator==(const optional<T>& a, nullopt_t) {
        return !a.has_value();
    }
    template <class T>
    bool operator!=(const optional<T>& a, nullopt_t) {
        return a.has_value();
    }
    template <class T, class U>
    bool operator==(const optional<T>& a, const U& b) {
        return a.has_value() && *a == b;
    }
    template <class T, class U>
    bool operator!=(const optional<T>& a, const U& b) {
        return !a.has_value() || *a != b;
    }

    // --- std::expected (C++23) and std::to_underlying -------------------------------------
    // Holds a value or an error; both members exist, so T and E need default constructors.

    template <class E>
    class unexpected {
    public:
        explicit unexpected(const E& error) : error_(error) {}
        const E& error() const { return error_; }

    private:
        E error_;
    };

    template <class E>
    class bad_expected_access : public exception {
    public:
        explicit bad_expected_access(const E& error) : exception("bad expected access"), error_(error) {}
        const E& error() const { return error_; }

    private:
        E error_;
    };

    template <class T, class E>
    class expected {
    public:
        expected() : has_(true), value_(), error_() {}
        expected(const T& value) : has_(true), value_(value), error_() {}
        expected(const unexpected<E>& error) : has_(false), value_(), error_(error.error()) {}
        bool has_value() const { return has_; }
        explicit operator bool() const { return has_; }
        T& value() {
            if (!has_) {
                throw bad_expected_access<E>(error_);
            }
            return value_;
        }
        const T& value() const {
            if (!has_) {
                throw bad_expected_access<E>(error_);
            }
            return value_;
        }
        const E& error() const { return error_; }
        T& operator*() {
            __cppi_bad_expected_access(has_);
            return value_;
        }
        const T& operator*() const {
            __cppi_bad_expected_access(has_);
            return value_;
        }
        T* operator->() {
            __cppi_bad_expected_access(has_);
            return &value_;
        }
        const T* operator->() const {
            __cppi_bad_expected_access(has_);
            return &value_;
        }
        T value_or(const T& fallback) const { return has_ ? value_ : fallback; }

    private:
        bool has_;
        T value_;
        E error_;
    };

    // --- std::variant (C++17): up to four alternatives -------------------------------------
    // The active alternative lives on the heap, so only it is ever constructed.

    struct __variant_none_c {};
    struct __variant_none_d {};
    // An alternative that says that there is nothing.
    struct monostate {};
    bool operator==(monostate, monostate) { return true; }
    bool operator<(monostate, monostate) { return false; }

    class bad_variant_access : public exception {
    public:
        bad_variant_access() : exception("bad variant access") {}
    };

    template <class A, class B, class C = __variant_none_c, class D = __variant_none_d>
    class variant {
    public:
        variant() : index_(0), a_(new A()), b_(0), c_(0), d_(0) {}
        variant(const A& value) : index_(0), a_(new A(value)), b_(0), c_(0), d_(0) {}
        variant(const B& value) : index_(1), a_(0), b_(new B(value)), c_(0), d_(0) {}
        variant(const C& value) : index_(2), a_(0), b_(0), c_(new C(value)), d_(0) {}
        variant(const D& value) : index_(3), a_(0), b_(0), c_(0), d_(new D(value)) {}
        variant(A&& value) : index_(0), a_(new A(std::move(value))), b_(0), c_(0), d_(0) {}
        variant(B&& value) : index_(1), a_(0), b_(new B(std::move(value))), c_(0), d_(0) {}
        variant(C&& value) : index_(2), a_(0), b_(0), c_(new C(std::move(value))), d_(0) {}
        variant(D&& value) : index_(3), a_(0), b_(0), c_(0), d_(new D(std::move(value))) {}
        // Something that becomes one of them: "hen", a string.
        template <class T>
            requires(__cppi_is_convertible<const T&, A>() || __cppi_is_convertible<const T&, B>() ||
                     __cppi_is_convertible<const T&, C>() || __cppi_is_convertible<const T&, D>())
        variant(const T& value) : index_(0), a_(0), b_(0), c_(0), d_(0) {
            put(value);
        }
        variant(const variant& other) : index_(0), a_(0), b_(0), c_(0), d_(0) { copy_from(other); }
        variant(variant&& other) : index_(other.index_), a_(other.a_), b_(other.b_), c_(other.c_), d_(other.d_) {
            other.a_ = 0;
            other.b_ = 0;
            other.c_ = 0;
            other.d_ = 0;
        }
        ~variant() { reset(); }
        variant& operator=(const variant& other) {
            if (this != &other) {
                reset();
                copy_from(other);
            }
            return *this;
        }

        int index() const { return index_; }
        template <class T, class... Args>
        T& emplace(Args&&... args) {
            *this = T(std::forward<Args>(args)...);
            return __get(static_cast<const T*>(0));
        }

        // Used by get, get_if, holds_alternative and visit: the pointer's type picks the alternative.
        int __index_of(const A*) const { return 0; }
        int __index_of(const B*) const { return 1; }
        int __index_of(const C*) const { return 2; }
        int __index_of(const D*) const { return 3; }
        A& __get(const A*) { return *a_; }
        B& __get(const B*) { return *b_; }
        C& __get(const C*) { return *c_; }
        D& __get(const D*) { return *d_; }
        const A& __get(const A*) const { return *a_; }
        const B& __get(const B*) const { return *b_; }
        const C& __get(const C*) const { return *c_; }
        const D& __get(const D*) const { return *d_; }

    private:
        void put(const A& value) { a_ = new A(value); }
        void put(const B& value) {
            index_ = 1;
            b_ = new B(value);
        }
        void put(const C& value) {
            index_ = 2;
            c_ = new C(value);
        }
        void put(const D& value) {
            index_ = 3;
            d_ = new D(value);
        }
        void reset() {
            delete a_;
            delete b_;
            delete c_;
            delete d_;
            a_ = 0;
            b_ = 0;
            c_ = 0;
            d_ = 0;
        }
        void copy_from(const variant& other) {
            index_ = other.index_;
            if (other.a_ != 0) {
                a_ = new A(*other.a_);
            }
            if (other.b_ != 0) {
                b_ = new B(*other.b_);
            }
            if (other.c_ != 0) {
                c_ = new C(*other.c_);
            }
            if (other.d_ != 0) {
                d_ = new D(*other.d_);
            }
        }

        int index_;
        A* a_;
        B* b_;
        C* c_;
        D* d_;
    };

    template <class T, class A, class B, class C, class D>
    bool holds_alternative(const variant<A, B, C, D>& v) {
        return v.index() == v.__index_of(static_cast<const T*>(0));
    }
    template <class T, class A, class B, class C, class D>
    T& get(variant<A, B, C, D>& v) {
        if (v.index() != v.__index_of(static_cast<const T*>(0))) {
            throw bad_variant_access();
        }
        return v.__get(static_cast<const T*>(0));
    }
    template <class T, class A, class B, class C, class D>
    const T& get(const variant<A, B, C, D>& v) {
        if (v.index() != v.__index_of(static_cast<const T*>(0))) {
            throw bad_variant_access();
        }
        return v.__get(static_cast<const T*>(0));
    }
    template <class T, class A, class B, class C, class D>
    T* get_if(variant<A, B, C, D>* v) {
        return v != 0 && holds_alternative<T>(*v) ? &v->__get(static_cast<const T*>(0)) : 0;
    }
    template <class T, class A, class B, class C, class D>
    const T* get_if(const variant<A, B, C, D>* v) {
        return v != 0 && holds_alternative<T>(*v) ? &v->__get(static_cast<const T*>(0)) : 0;
    }
    template <class A, class B, class C, class D, class F, class V>
    decltype(auto) __visit(F& f, V& v) {
        if (v.index() == 0) {
            return f(v.__get(static_cast<const A*>(0)));
        }
        if constexpr (!__cppi_is_same<C, __variant_none_c>()) {
            if (v.index() == 2) {
                return f(v.__get(static_cast<const C*>(0)));
            }
        }
        if constexpr (!__cppi_is_same<D, __variant_none_d>()) {
            if (v.index() == 3) {
                return f(v.__get(static_cast<const D*>(0)));
            }
        }
        return f(v.__get(static_cast<const B*>(0)));
    }
    template <class F, class A, class B, class C, class D>
    decltype(auto) visit(F f, variant<A, B, C, D>& v) {
        return __visit<A, B, C, D>(f, v);
    }
    template <class F, class A, class B, class C, class D>
    decltype(auto) visit(F f, const variant<A, B, C, D>& v) {
        return __visit<A, B, C, D>(f, v);
    }
    template <class A, class B, class C, class D>
    bool operator==(const variant<A, B, C, D>& x, const variant<A, B, C, D>& y) {
        return x.index() == y.index() &&
               visit([&](const auto& held) { return held == y.__get(&held); }, x);
    }
    template <class A, class B, class C, class D>
    bool operator!=(const variant<A, B, C, D>& x, const variant<A, B, C, D>& y) {
        return !(x == y);
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::values() noexcept {
    return {LibraryPart::Topic::Values, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
