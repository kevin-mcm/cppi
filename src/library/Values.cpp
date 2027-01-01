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
    "bad_expected_access",
    "bad_optional_access",
    "bad_variant_access",
    "expected",
    "get",
    "get_if",
    "holds_alternative",
    "make_tuple",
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
    bool operator==(const __tuple_none&, const __tuple_none&) {
        return true;
    }
    bool operator<(const __tuple_none&, const __tuple_none&) {
        return false;
    }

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
    template <class A, class B, class C, class D>
    bool operator==(const tuple<A, B, C, D>& x, const tuple<A, B, C, D>& y) {
        return x.__0 == y.__0 && x.__1 == y.__1 && x.__2 == y.__2 && x.__3 == y.__3;
    }
    template <class A, class B, class C, class D>
    bool operator!=(const tuple<A, B, C, D>& x, const tuple<A, B, C, D>& y) {
        return !(x == y);
    }
    template <class A, class B, class C, class D>
    bool operator<(const tuple<A, B, C, D>& x, const tuple<A, B, C, D>& y) {
        if (x.__0 < y.__0) return true;
        if (y.__0 < x.__0) return false;
        if (x.__1 < y.__1) return true;
        if (y.__1 < x.__1) return false;
        if (x.__2 < y.__2) return true;
        if (y.__2 < x.__2) return false;
        return x.__3 < y.__3;
    }
    template <class A, class B, class C, class D>
    bool operator>(const tuple<A, B, C, D>& x, const tuple<A, B, C, D>& y) {
        return y < x;
    }
    template <class A, class B, class C, class D>
    bool operator<=(const tuple<A, B, C, D>& x, const tuple<A, B, C, D>& y) {
        return !(y < x);
    }
    template <class A, class B, class C, class D>
    bool operator>=(const tuple<A, B, C, D>& x, const tuple<A, B, C, D>& y) {
        return !(x < y);
    }
    // std::tie(a, b) = ...: the variables' addresses, assigned element by element.
    template <class A, class B>
    struct __tie2 {
        A* __0;
        B* __1;
        __tie2& operator=(const pair<A, B>& p) {
            *__0 = p.first;
            *__1 = p.second;
            return *this;
        }
        __tie2& operator=(const tuple<A, B>& t) {
            *__0 = t.__0;
            *__1 = t.__1;
            return *this;
        }
    };
    template <class A, class B, class C>
    struct __tie3 {
        A* __0;
        B* __1;
        C* __2;
        __tie3& operator=(const tuple<A, B, C>& t) {
            *__0 = t.__0;
            *__1 = t.__1;
            *__2 = t.__2;
            return *this;
        }
    };
    template <class A, class B>
    __tie2<A, B> tie(A& a, B& b) {
        __tie2<A, B> t;
        t.__0 = &a;
        t.__1 = &b;
        return t;
    }
    template <class A, class B, class C>
    __tie3<A, B, C> tie(A& a, B& b, C& c) {
        __tie3<A, B, C> t;
        t.__0 = &a;
        t.__1 = &b;
        t.__2 = &c;
        return t;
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
        optional() : has_(false), value_() {}
        optional(nullopt_t) : has_(false), value_() {}
        optional(const T& value) : has_(true), value_(value) {}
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
        T* operator->() {
            __cppi_bad_access(has_);
            return &value_;
        }
        T value_or(const T& fallback) const { return has_ ? value_ : fallback; }
        void reset() { has_ = false; }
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
        variant(const variant& other) : index_(0), a_(0), b_(0), c_(0), d_(0) { copy_from(other); }
        ~variant() { reset(); }
        variant& operator=(const variant& other) {
            if (this != &other) {
                reset();
                copy_from(other);
            }
            return *this;
        }

        int index() const { return index_; }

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
    T* get_if(variant<A, B, C, D>* v) {
        if (v == 0 || v->index() != v->__index_of(static_cast<const T*>(0))) {
            return 0;
        }
        return &v->__get(static_cast<const T*>(0));
    }
    template <class F, class A, class B, class C, class D>
    auto visit(F f, const variant<A, B, C, D>& v) {
        if constexpr (__cppi_is_same<C, __variant_none_c>()) {
            if (v.index() == 0) {
                return f(v.__get(static_cast<const A*>(0)));
            }
            return f(v.__get(static_cast<const B*>(0)));
        } else if constexpr (__cppi_is_same<D, __variant_none_d>()) {
            if (v.index() == 0) {
                return f(v.__get(static_cast<const A*>(0)));
            }
            if (v.index() == 1) {
                return f(v.__get(static_cast<const B*>(0)));
            }
            return f(v.__get(static_cast<const C*>(0)));
        } else {
            if (v.index() == 0) {
                return f(v.__get(static_cast<const A*>(0)));
            }
            if (v.index() == 1) {
                return f(v.__get(static_cast<const B*>(0)));
            }
            if (v.index() == 2) {
                return f(v.__get(static_cast<const C*>(0)));
            }
            return f(v.__get(static_cast<const D*>(0)));
        }
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::values() noexcept {
    return {LibraryPart::Topic::Values, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
