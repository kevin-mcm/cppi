/// @file Concurrency.cpp
/// @brief The part of the library about threads: std::thread, locks, atomics, time.
///
/// Like the rest of the library, it runs at once: a thread only loses its turn
/// before an instruction of the program, or when it has to wait. So several steps
/// here, as giving a mutex back and starting to wait, are a single one for the
/// other threads.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/Prelude.hpp"

#include <algorithm>
#include <array>
#include <cctype>

namespace cppi::library {

namespace {

/// Words that only mean something with this part of the library.
constexpr std::array<std::string_view, 40> kWords = {"adopt_lock",
                                                     "atomic",
                                                     "barrier",
                                                     "call_once",
                                                     "centi",
                                                     "chrono",
                                                     "chrono_literals",
                                                     "cref",
                                                     "cv_status",
                                                     "deci",
                                                     "defer_lock",
                                                     "errc",
                                                     "error_code",
                                                     "giga",
                                                     "jthread",
                                                     "kilo",
                                                     "latch",
                                                     "lock",
                                                     "lock_guard",
                                                     "make_error_code",
                                                     "mega",
                                                     "memory_order",
                                                     "micro",
                                                     "milli",
                                                     "mutex",
                                                     "nano",
                                                     "once_flag",
                                                     "ratio",
                                                     "ref",
                                                     "reference_wrapper",
                                                     "scoped_lock",
                                                     "shared_lock",
                                                     "stop_source",
                                                     "stop_token",
                                                     "system_error",
                                                     "this_thread",
                                                     "thread",
                                                     "try_lock",
                                                     "try_to_lock",
                                                     "unique_lock"};

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- Errors of the system ---------------------------------------------------------------

    enum class errc {
        operation_not_permitted = 1,
        no_such_process = 3,
        resource_unavailable_try_again = 11,
        invalid_argument = 22,
        resource_deadlock_would_occur = 35
    };
    class error_code {
    public:
        error_code() : value_(0) {}
        error_code(errc error) : value_(static_cast<int>(error)) {}
        int value() const { return value_; }
        string message() const {
            switch (value_) {
                case 0: return string("Success");
                case 1: return string("Operation not permitted");
                case 3: return string("No such process");
                case 11: return string("Resource temporarily unavailable");
                case 22: return string("Invalid argument");
                case 35: return string("Resource deadlock avoided");
            }
            return string("Unknown error ") + to_string(value_);
        }
        explicit operator bool() const { return value_ != 0; }

    private:
        int value_;
    };
    bool operator==(const error_code& a, const error_code& b) { return a.value() == b.value(); }
    bool operator!=(const error_code& a, const error_code& b) { return a.value() != b.value(); }
    bool operator==(const error_code& a, errc b) { return a.value() == static_cast<int>(b); }
    bool operator!=(const error_code& a, errc b) { return a.value() != static_cast<int>(b); }
    error_code make_error_code(errc error) { return error_code(error); }

    class system_error : public runtime_error {
    public:
        system_error(error_code code) : runtime_error(code.message()), code_(code) {}
        system_error(error_code code, const string& what) : runtime_error(what + ": " + code.message()), code_(code) {}
        system_error(error_code code, const char* what) : system_error(code, string(what)) {}
        const error_code& code() const { return code_; }

    private:
        error_code code_;
    };

    // --- References that can be copied ---------------------------------------------------------

    template <class T>
    class reference_wrapper {
    public:
        using type = T;
        reference_wrapper(T& object) : p_(&object) {}
        T& get() const { return *p_; }
        operator T&() const { return *p_; }
        auto operator()() const { return (*p_)(); }
        template <class A>
        auto operator()(A a) const { return (*p_)(std::move(a)); }
        template <class A, class B>
        auto operator()(A a, B b) const { return (*p_)(std::move(a), std::move(b)); }

    private:
        T* p_;
    };
    template <class T>
    class __const_reference {
    public:
        using type = T;
        __const_reference(const T& object) : p_(&object) {}
        const T& get() const { return *p_; }
        operator const T&() const { return *p_; }

    private:
        const T* p_;
    };
    template <class T>
    reference_wrapper<T> ref(T& object) { return reference_wrapper<T>(object); }
    template <class T>
    reference_wrapper<T> ref(reference_wrapper<T> object) { return object; }
    template <class T>
    __const_reference<T> cref(const T& object) { return __const_reference<T>(object); }

    // `__common<A, B>` names the type of a sum of an `A` and a `B` (the library has no decltype).
    template <class A, class B>
    struct __common;

    // --- Ratios -----------------------------------------------------------------------------------

    constexpr long __gcd(long a, long b) { return b == 0 ? (a < 0 ? -a : a) : __gcd(b, a % b); }

    template <long N, long D = 1>
    struct ratio {
        static constexpr long num = (D < 0 ? -N : N) / __gcd(N, D);
        static constexpr long den = (D < 0 ? -D : D) / __gcd(N, D);
    };
    using nano = ratio<1, 1000000000>;
    using micro = ratio<1, 1000000>;
    using milli = ratio<1, 1000>;
    using centi = ratio<1, 100>;
    using deci = ratio<1, 10>;
    using kilo = ratio<1000>;
    using mega = ratio<1000000>;
    using giga = ratio<1000000000>;

    // --- Time -------------------------------------------------------------------------------------

    namespace chrono {
        // True if a whole number of units of `From` is always a whole number of units of `To`.
        template <class From, class To>
        constexpr bool __exact() { return (From::num * To::den) % (From::den * To::num) == 0; }

        template <class Rep, class Period = ratio<1>>
        class duration {
        public:
            using rep = Rep;
            using period = Period;

            constexpr duration() : r_() {}
            template <class R2>
                requires (!__cppi_is_class<R2>() && (__cppi_is_floating_point<Rep>() || !__cppi_is_floating_point<R2>()))
            constexpr explicit duration(const R2& r) : r_(static_cast<Rep>(r)) {}
            template <class R2, class P2>
                requires (__cppi_is_floating_point<Rep>() ||
                          (!__cppi_is_floating_point<R2>() && __exact<P2, Period>()))
            constexpr duration(const duration<R2, P2>& d) : r_(duration_cast<duration<Rep, Period>>(d).count()) {}

            constexpr Rep count() const { return r_; }

            constexpr duration<Rep, Period> operator+() const { return *this; }
            constexpr duration<Rep, Period> operator-() const { return duration<Rep, Period>(-r_); }
            duration<Rep, Period>& operator++() { ++r_; return *this; }
            duration<Rep, Period> operator++(int) { return duration<Rep, Period>(r_++); }
            duration<Rep, Period>& operator--() { --r_; return *this; }
            duration<Rep, Period> operator--(int) { return duration<Rep, Period>(r_--); }
            duration<Rep, Period>& operator+=(const duration<Rep, Period>& d) { r_ += d.count(); return *this; }
            duration<Rep, Period>& operator-=(const duration<Rep, Period>& d) { r_ -= d.count(); return *this; }
            duration<Rep, Period>& operator*=(const Rep& n) { r_ *= n; return *this; }
            duration<Rep, Period>& operator/=(const Rep& n) { r_ /= n; return *this; }
            duration<Rep, Period>& operator%=(const Rep& n) { r_ %= n; return *this; }

            static constexpr duration<Rep, Period> zero() { return duration<Rep, Period>(0); }

        private:
            Rep r_;
        };

        template <class To, class R, class P>
        constexpr To duration_cast(const duration<R, P>& d) {
            using Q = typename To::period;
            using S = typename To::rep;
            using F = ratio<P::num * Q::den, P::den * Q::num>;
            if constexpr (__cppi_is_floating_point<R>() || __cppi_is_floating_point<S>()) {
                return To(static_cast<S>(static_cast<double>(d.count()) * F::num / F::den));
            } else {
                return To(static_cast<S>(static_cast<long>(d.count()) * F::num / F::den));
            }
        }

        // Operations between two durations happen in the largest unit that holds both exactly.
        template <class R1, class P1, class R2, class P2>
        constexpr auto operator+(const duration<R1, P1>& a, const duration<R2, P2>& b) {
            using R = __common<R1, R2>;
            using C = duration<R, ratio<__gcd(P1::num, P2::num), P1::den / __gcd(P1::den, P2::den) * P2::den>>;
            return C(C(a).count() + C(b).count());
        }
        template <class R1, class P1, class R2, class P2>
        constexpr auto operator-(const duration<R1, P1>& a, const duration<R2, P2>& b) {
            using R = __common<R1, R2>;
            using C = duration<R, ratio<__gcd(P1::num, P2::num), P1::den / __gcd(P1::den, P2::den) * P2::den>>;
            return C(C(a).count() - C(b).count());
        }
        template <class R1, class P1, class R2, class P2>
        constexpr auto operator%(const duration<R1, P1>& a, const duration<R2, P2>& b) {
            using R = __common<R1, R2>;
            using C = duration<R, ratio<__gcd(P1::num, P2::num), P1::den / __gcd(P1::den, P2::den) * P2::den>>;
            return C(C(a).count() % C(b).count());
        }
        template <class R1, class P1, class R2, class P2>
        constexpr auto operator/(const duration<R1, P1>& a, const duration<R2, P2>& b) {
            using R = __common<R1, R2>;
            using C = duration<R, ratio<__gcd(P1::num, P2::num), P1::den / __gcd(P1::den, P2::den) * P2::den>>;
            return C(a).count() / C(b).count();
        }
        template <class R, class P, class S>
            requires (!__cppi_is_class<S>())
        constexpr auto operator*(const duration<R, P>& d, const S& n) {
            using T = __common<R, S>;
            return duration<T, P>(d.count() * n);
        }
        template <class S, class R, class P>
            requires (!__cppi_is_class<S>())
        constexpr auto operator*(const S& n, const duration<R, P>& d) { return d * n; }
        template <class R, class P, class S>
            requires (!__cppi_is_class<S>())
        constexpr auto operator/(const duration<R, P>& d, const S& n) {
            using T = __common<R, S>;
            return duration<T, P>(d.count() / n);
        }
        template <class R, class P, class S>
            requires (!__cppi_is_class<S>())
        constexpr auto operator%(const duration<R, P>& d, const S& n) {
            using T = __common<R, S>;
            return duration<T, P>(d.count() % n);
        }

        // Less than, equal or greater than 0, as `a` is less than, equal or greater than `b`.
        template <class R1, class P1, class R2, class P2>
        constexpr int __compare(const duration<R1, P1>& a, const duration<R2, P2>& b) {
            const auto x = (a - b).count();
            return x < 0 ? -1 : (x > 0 ? 1 : 0);
        }
        template <class R1, class P1, class R2, class P2>
        constexpr bool operator==(const duration<R1, P1>& a, const duration<R2, P2>& b) { return __compare(a, b) == 0; }
        template <class R1, class P1, class R2, class P2>
        constexpr bool operator!=(const duration<R1, P1>& a, const duration<R2, P2>& b) { return __compare(a, b) != 0; }
        template <class R1, class P1, class R2, class P2>
        constexpr bool operator<(const duration<R1, P1>& a, const duration<R2, P2>& b) { return __compare(a, b) < 0; }
        template <class R1, class P1, class R2, class P2>
        constexpr bool operator<=(const duration<R1, P1>& a, const duration<R2, P2>& b) { return __compare(a, b) <= 0; }
        template <class R1, class P1, class R2, class P2>
        constexpr bool operator>(const duration<R1, P1>& a, const duration<R2, P2>& b) { return __compare(a, b) > 0; }
        template <class R1, class P1, class R2, class P2>
        constexpr bool operator>=(const duration<R1, P1>& a, const duration<R2, P2>& b) { return __compare(a, b) >= 0; }

        using nanoseconds = duration<long, nano>;
        using microseconds = duration<long, micro>;
        using milliseconds = duration<long, milli>;
        using seconds = duration<long>;
        using minutes = duration<long, ratio<60>>;
        using hours = duration<long, ratio<3600>>;

        // How long to wait for, in nanoseconds: at most a hundred years.
        template <class R, class P>
        long __wait(const duration<R, P>& d) {
            if (d > hours(876000)) {
                return 3153600000000000000;
            }
            const long time = duration_cast<nanoseconds>(d).count();
            return time < 0 ? 0 : time;
        }

        template <class Clock, class Duration = nanoseconds>
        class time_point {
        public:
            using clock = Clock;
            using duration = Duration;

            constexpr time_point() : d_() {}
            constexpr explicit time_point(const Duration& d) : d_(d) {}
            template <class D2>
            constexpr time_point(const time_point<Clock, D2>& t) : d_(t.time_since_epoch()) {}

            constexpr Duration time_since_epoch() const { return d_; }
            time_point<Clock, Duration>& operator+=(const Duration& d) { d_ += d; return *this; }
            time_point<Clock, Duration>& operator-=(const Duration& d) { d_ -= d; return *this; }

        private:
            Duration d_;
        };
        template <class To, class C, class D>
        constexpr time_point<C, To> time_point_cast(const time_point<C, D>& t) {
            return time_point<C, To>(duration_cast<To>(t.time_since_epoch()));
        }
        template <class C, class D>
        constexpr time_point<C, D> __moment(const D& d) { return time_point<C, D>(d); }
        template <class C, class D, class R, class P>
        constexpr auto operator+(const time_point<C, D>& t, const duration<R, P>& d) {
            return __moment<C>(t.time_since_epoch() + d);
        }
        template <class R, class P, class C, class D>
        constexpr auto operator+(const duration<R, P>& d, const time_point<C, D>& t) { return t + d; }
        template <class C, class D, class R, class P>
        constexpr auto operator-(const time_point<C, D>& t, const duration<R, P>& d) { return t + -d; }
        template <class C, class D1, class D2>
        constexpr auto operator-(const time_point<C, D1>& a, const time_point<C, D2>& b) {
            return a.time_since_epoch() - b.time_since_epoch();
        }
        template <class C, class D1, class D2>
        constexpr bool operator==(const time_point<C, D1>& a, const time_point<C, D2>& b) {
            return a.time_since_epoch() == b.time_since_epoch();
        }
        template <class C, class D1, class D2>
        constexpr bool operator!=(const time_point<C, D1>& a, const time_point<C, D2>& b) {
            return a.time_since_epoch() != b.time_since_epoch();
        }
        template <class C, class D1, class D2>
        constexpr bool operator<(const time_point<C, D1>& a, const time_point<C, D2>& b) {
            return a.time_since_epoch() < b.time_since_epoch();
        }
        template <class C, class D1, class D2>
        constexpr bool operator<=(const time_point<C, D1>& a, const time_point<C, D2>& b) {
            return a.time_since_epoch() <= b.time_since_epoch();
        }
        template <class C, class D1, class D2>
        constexpr bool operator>(const time_point<C, D1>& a, const time_point<C, D2>& b) {
            return a.time_since_epoch() > b.time_since_epoch();
        }
        template <class C, class D1, class D2>
        constexpr bool operator>=(const time_point<C, D1>& a, const time_point<C, D2>& b) {
            return a.time_since_epoch() >= b.time_since_epoch();
        }

        // The time is the one of the program: it counts from its start, and a sleep takes no real time.
        class steady_clock {
        public:
            using rep = long;
            using period = nano;
            using duration = chrono::nanoseconds;
            using time_point = chrono::time_point<steady_clock>;
            static constexpr bool is_steady = true;
            static time_point now() { return time_point(nanoseconds(__cppi_now())); }
        };
        class system_clock {
        public:
            using rep = long;
            using period = nano;
            using duration = chrono::nanoseconds;
            using time_point = chrono::time_point<system_clock>;
            static constexpr bool is_steady = false;
            static time_point now() { return time_point(nanoseconds(1798761600000000000 + __cppi_now())); }  // 2027
        };
        using high_resolution_clock = steady_clock;
    }

    namespace literals {
    namespace chrono_literals {
        constexpr chrono::hours operator""h(unsigned long long n) { return chrono::hours(n); }
        constexpr chrono::minutes operator""min(unsigned long long n) { return chrono::minutes(n); }
        constexpr chrono::seconds operator""s(unsigned long long n) { return chrono::seconds(n); }
        constexpr chrono::milliseconds operator""ms(unsigned long long n) { return chrono::milliseconds(n); }
        constexpr chrono::microseconds operator""us(unsigned long long n) { return chrono::microseconds(n); }
        constexpr chrono::nanoseconds operator""ns(unsigned long long n) { return chrono::nanoseconds(n); }
        constexpr chrono::duration<double, ratio<3600>> operator""h(long double n) {
            return chrono::duration<double, ratio<3600>>(n);
        }
        constexpr chrono::duration<double, ratio<60>> operator""min(long double n) {
            return chrono::duration<double, ratio<60>>(n);
        }
        constexpr chrono::duration<double> operator""s(long double n) { return chrono::duration<double>(n); }
        constexpr chrono::duration<double, milli> operator""ms(long double n) { return chrono::duration<double, milli>(n); }
        constexpr chrono::duration<double, micro> operator""us(long double n) { return chrono::duration<double, micro>(n); }
        constexpr chrono::duration<double, nano> operator""ns(long double n) { return chrono::duration<double, nano>(n); }
    }
    }
    namespace literals { using namespace chrono_literals; }
    namespace chrono { using namespace literals::chrono_literals; }

    // --- std::atomic -------------------------------------------------------------------------------

    enum class memory_order { relaxed, consume, acquire, release, acq_rel, seq_cst };
    constexpr memory_order memory_order_relaxed = memory_order::relaxed;
    constexpr memory_order memory_order_consume = memory_order::consume;
    constexpr memory_order memory_order_acquire = memory_order::acquire;
    constexpr memory_order memory_order_release = memory_order::release;
    constexpr memory_order memory_order_acq_rel = memory_order::acq_rel;
    constexpr memory_order memory_order_seq_cst = memory_order::seq_cst;

    // The operations that __cppi_atomic_begin() tells apart: 0 reads, 1 writes, 2 does both.
    template <class T>
    class atomic {
    public:
        using value_type = T;
        constexpr atomic() : value_(), sync_(0) {}
        constexpr atomic(T value) : value_(value), sync_(0) {}
        atomic(const atomic<T>&) = delete;
        atomic<T>& operator=(const atomic<T>&) = delete;

        T operator=(T value) {
            store(value);
            return value;
        }
        operator T() const { return load(); }
        bool is_lock_free() const { return true; }

        void store(T value, memory_order order = memory_order::seq_cst) {
            __cppi_atomic_begin(&sync_, 1, static_cast<int>(order));
            value_ = value;
            __cppi_atomic_end();
        }
        T load(memory_order order = memory_order::seq_cst) const {
            __cppi_atomic_begin(&sync_, 0, static_cast<int>(order));
            T value = value_;
            __cppi_atomic_end();
            return value;
        }
        T exchange(T value, memory_order order = memory_order::seq_cst) {
            __cppi_atomic_begin(&sync_, 2, static_cast<int>(order));
            T old = value_;
            value_ = value;
            __cppi_atomic_end();
            return old;
        }
        bool compare_exchange_strong(T& expected, T desired, memory_order order = memory_order::seq_cst) {
            T now = load(memory_order::relaxed);
            if (now == expected) {
                exchange(desired, order);
                return true;
            }
            expected = load(order);
            return false;
        }
        bool compare_exchange_strong(T& expected, T desired, memory_order success, memory_order failure) {
            T now = load(memory_order::relaxed);
            if (now == expected) {
                exchange(desired, success);
                return true;
            }
            expected = load(failure);
            return false;
        }
        bool compare_exchange_weak(T& expected, T desired, memory_order order = memory_order::seq_cst) {
            return compare_exchange_strong(expected, desired, order);
        }
        bool compare_exchange_weak(T& expected, T desired, memory_order success, memory_order failure) {
            return compare_exchange_strong(expected, desired, success, failure);
        }

        template <class N>
        T fetch_add(N n, memory_order order = memory_order::seq_cst) {
            return exchange(static_cast<T>(value() + n), order);
        }
        template <class N>
        T fetch_sub(N n, memory_order order = memory_order::seq_cst) {
            return exchange(static_cast<T>(value() - n), order);
        }
        T fetch_and(T n, memory_order order = memory_order::seq_cst) {
            return exchange(static_cast<T>(value() & n), order);
        }
        T fetch_or(T n, memory_order order = memory_order::seq_cst) {
            return exchange(static_cast<T>(value() | n), order);
        }
        T fetch_xor(T n, memory_order order = memory_order::seq_cst) {
            return exchange(static_cast<T>(value() ^ n), order);
        }
        T operator++() { return static_cast<T>(fetch_add(1) + 1); }
        T operator++(int) { return fetch_add(1); }
        T operator--() { return static_cast<T>(fetch_sub(1) - 1); }
        T operator--(int) { return fetch_sub(1); }
        template <class N>
        T operator+=(N n) { return static_cast<T>(fetch_add(n) + n); }
        template <class N>
        T operator-=(N n) { return static_cast<T>(fetch_sub(n) - n); }
        T operator&=(T n) { return static_cast<T>(fetch_and(n) & n); }
        T operator|=(T n) { return static_cast<T>(fetch_or(n) | n); }
        T operator^=(T n) { return static_cast<T>(fetch_xor(n) ^ n); }

        void wait(T old, memory_order order = memory_order::seq_cst) const {
            while (load(order) == old) {
                __cppi_wait(&sync_, -1);
            }
        }
        void notify_one() { __cppi_notify(&sync_, false); }
        void notify_all() { __cppi_notify(&sync_, true); }

        // Waits until it is not `old`, or `limit` nanoseconds pass: false then.
        bool __wait_for(T old, long limit) const {
            while (load() == old) {
                if (!__cppi_wait(&sync_, limit)) {
                    return load() != old;
                }
            }
            return true;
        }

    private:
        // The value before an operation that is about to replace it.
        T value() const {
            __cppi_atomic_begin(&sync_, 2, 0);
            T now = value_;
            __cppi_atomic_end();
            return now;
        }
        T value_;
        mutable long sync_;  // where the threads tell each other what they did
    };
    using atomic_bool = atomic<bool>;
    using atomic_char = atomic<char>;
    using atomic_short = atomic<short>;
    using atomic_int = atomic<int>;
    using atomic_uint = atomic<unsigned int>;
    using atomic_long = atomic<long>;
    using atomic_ulong = atomic<unsigned long>;
    using atomic_llong = atomic<long long>;
    using atomic_size_t = atomic<unsigned long>;

    class atomic_flag {
    public:
        constexpr atomic_flag() : set_(false) {}
        atomic_flag(const atomic_flag&) = delete;
        atomic_flag& operator=(const atomic_flag&) = delete;
        bool test_and_set(memory_order order = memory_order::seq_cst) {
            const bool was = set_.exchange(true, order);
            if (was) {
                set_.load(memory_order::relaxed);  // it may ask again and again
            }
            return was;
        }
        void clear(memory_order order = memory_order::seq_cst) { set_.store(false, order); }
        bool test(memory_order order = memory_order::seq_cst) const { return set_.load(order); }
        void wait(bool old, memory_order order = memory_order::seq_cst) const { set_.wait(old, order); }
        void notify_one() { set_.notify_one(); }
        void notify_all() { set_.notify_all(); }

    private:
        atomic<bool> set_;
    };

    // --- std::thread -------------------------------------------------------------------------------

    class __thread_id {
    public:
        __thread_id() : __number(0) {}
        explicit __thread_id(long number) : __number(number) {}
        long __number;
    };
    bool operator==(const __thread_id& a, const __thread_id& b) { return a.__number == b.__number; }
    bool operator!=(const __thread_id& a, const __thread_id& b) { return a.__number != b.__number; }
    bool operator<(const __thread_id& a, const __thread_id& b) { return a.__number < b.__number; }
    bool operator<=(const __thread_id& a, const __thread_id& b) { return a.__number <= b.__number; }
    bool operator>(const __thread_id& a, const __thread_id& b) { return a.__number > b.__number; }
    bool operator>=(const __thread_id& a, const __thread_id& b) { return a.__number >= b.__number; }
    ostream& operator<<(ostream& out, const __thread_id& id) {
        if (id.__number == 0) {
            return out << "thread::id of a non-executing thread";
        }
        return out << id.__number;
    }

    // What a thread runs: a function with its own copy of the arguments.
    class __task {
    public:
        virtual ~__task() {}
        virtual void run() = 0;
    };
    template <class F>
    class __task0 : public __task {
    public:
        __task0(F& f) : f_(std::move(f)) {}
        void run() { __cppi_invoke(f_); }

    private:
        F f_;
    };
    template <class F, class A>
    class __task1 : public __task {
    public:
        __task1(F& f, A& a) : f_(std::move(f)), a_(std::move(a)) {}
        void run() { __cppi_invoke(f_, std::move(a_)); }

    private:
        F f_;
        A a_;
    };
    template <class F, class A, class B>
    class __task2 : public __task {
    public:
        __task2(F& f, A& a, B& b) : f_(std::move(f)), a_(std::move(a)), b_(std::move(b)) {}
        void run() { __cppi_invoke(f_, std::move(a_), std::move(b_)); }

    private:
        F f_;
        A a_;
        B b_;
    };
    template <class F, class A, class B, class C>
    class __task3 : public __task {
    public:
        __task3(F& f, A& a, B& b, C& c) : f_(std::move(f)), a_(std::move(a)), b_(std::move(b)), c_(std::move(c)) {}
        void run() { __cppi_invoke(f_, std::move(a_), std::move(b_), std::move(c_)); }

    private:
        F f_;
        A a_;
        B b_;
        C c_;
    };
    template <class F, class A, class B, class C, class D>
    class __task4 : public __task {
    public:
        __task4(F& f, A& a, B& b, C& c, D& d)
            : f_(std::move(f)), a_(std::move(a)), b_(std::move(b)), c_(std::move(c)), d_(std::move(d)) {}
        void run() { __cppi_invoke(f_, std::move(a_), std::move(b_), std::move(c_), std::move(d_)); }

    private:
        F f_;
        A a_;
        B b_;
        C c_;
        D d_;
    };
    template <class F, class A, class B, class C, class D, class E>
    class __task5 : public __task {
    public:
        __task5(F& f, A& a, B& b, C& c, D& d, E& e)
            : f_(std::move(f)), a_(std::move(a)), b_(std::move(b)), c_(std::move(c)), d_(std::move(d)),
              e_(std::move(e)) {}
        void run() { __cppi_invoke(f_, std::move(a_), std::move(b_), std::move(c_), std::move(d_), std::move(e_)); }

    private:
        F f_;
        A a_;
        B b_;
        C c_;
        D d_;
        E e_;
    };
    void __run_task(__task* task) {
        task->run();
        delete task;
    }
    long __start_thread(__task* task) {
        const long id = __cppi_thread_start(__run_task, task);
        if (id == 0) {
            delete task;
            throw system_error(errc::resource_unavailable_try_again);
        }
        return id;
    }

    class thread {
    public:
        using id = __thread_id;

        thread() : id_(0) {}
        template <class F>
            requires (!__cppi_is_same<F, thread>())
        explicit thread(F f) : id_(__start_thread(new __task0<F>(f))) {}
        template <class F, class A>
        explicit thread(F f, A a) : id_(__start_thread(new __task1<F, A>(f, a))) {}
        template <class F, class A, class B>
        explicit thread(F f, A a, B b) : id_(__start_thread(new __task2<F, A, B>(f, a, b))) {}
        template <class F, class A, class B, class C>
        explicit thread(F f, A a, B b, C c) : id_(__start_thread(new __task3<F, A, B, C>(f, a, b, c))) {}
        template <class F, class A, class B, class C, class D>
        explicit thread(F f, A a, B b, C c, D d) : id_(__start_thread(new __task4<F, A, B, C, D>(f, a, b, c, d))) {}
        template <class F, class A, class B, class C, class D, class E>
        explicit thread(F f, A a, B b, C c, D d, E e)
            : id_(__start_thread(new __task5<F, A, B, C, D, E>(f, a, b, c, d, e))) {}
        thread(const thread&) = delete;
        thread& operator=(const thread&) = delete;
        thread(thread&& other) : id_(other.id_) { other.id_ = 0; }
        thread& operator=(thread&& other) {
            __end();
            id_ = other.id_;
            other.id_ = 0;
            return *this;
        }
        ~thread() { __end(); }

        bool joinable() const { return id_ != 0; }
        void join() {
            if (id_ == 0) {
                throw system_error(errc::invalid_argument);
            }
            if (id_ == __cppi_thread_id()) {
                throw system_error(errc::resource_deadlock_would_occur);
            }
            __cppi_thread_join(id_);
            id_ = 0;
        }
        void detach() {
            if (id_ == 0) {
                throw system_error(errc::invalid_argument);
            }
            __cppi_thread_detach(id_);
            id_ = 0;
        }
        void swap(thread& other) {
            const long mine = id_;
            id_ = other.id_;
            other.id_ = mine;
        }
        __thread_id get_id() const { return __thread_id(id_); }
        static unsigned int hardware_concurrency() { return 4; }

    private:
        void __end() {
            if (id_ != 0) {
                __cppi_thread_not_joined();
            }
        }
        long id_;  // 0: none
    };

    namespace this_thread {
        __thread_id get_id() { return __thread_id(__cppi_thread_id()); }
        void yield() { __cppi_yield(); }
        template <class R, class P>
        void sleep_for(const chrono::duration<R, P>& time) { __cppi_sleep(chrono::__wait(time)); }
        template <class C, class D>
        void sleep_until(const chrono::time_point<C, D>& moment) { __cppi_sleep(chrono::__wait(moment - C::now())); }
    }

    // --- Locks -------------------------------------------------------------------------------------

    struct defer_lock_t {};
    struct try_to_lock_t {};
    struct adopt_lock_t {};
    constexpr defer_lock_t defer_lock{};
    constexpr try_to_lock_t try_to_lock{};
    constexpr adopt_lock_t adopt_lock{};

    // The first cell of the state says who has the lock, and the second how many times. The second
    // argument of __cppi_lock() is how it is taken (0: by one thread, 1: by one thread several times,
    // 2: by all those that only read), and the last one how long to wait (-1: for ever).
    class mutex {
    public:
        mutex() { state_[0] = 0; state_[1] = 0; }
        mutex(const mutex&) = delete;
        mutex& operator=(const mutex&) = delete;
        void lock() { __cppi_lock(state_, 0, -1); }
        bool try_lock() { return __cppi_lock(state_, 0, 0); }
        void unlock() { __cppi_unlock(state_, 0); }

    private:
        long state_[2];
    };
    class recursive_mutex {
    public:
        recursive_mutex() { state_[0] = 0; state_[1] = 0; }
        recursive_mutex(const recursive_mutex&) = delete;
        recursive_mutex& operator=(const recursive_mutex&) = delete;
        void lock() { __cppi_lock(state_, 1, -1); }
        bool try_lock() { return __cppi_lock(state_, 1, 0); }
        void unlock() { __cppi_unlock(state_, 1); }

    private:
        long state_[2];
    };
    class timed_mutex {
    public:
        timed_mutex() { state_[0] = 0; state_[1] = 0; }
        timed_mutex(const timed_mutex&) = delete;
        timed_mutex& operator=(const timed_mutex&) = delete;
        void lock() { __cppi_lock(state_, 0, -1); }
        bool try_lock() { return __cppi_lock(state_, 0, 0); }
        template <class R, class P>
        bool try_lock_for(const chrono::duration<R, P>& time) { return __cppi_lock(state_, 0, chrono::__wait(time)); }
        template <class C, class D>
        bool try_lock_until(const chrono::time_point<C, D>& moment) { return try_lock_for(moment - C::now()); }
        void unlock() { __cppi_unlock(state_, 0); }

    private:
        long state_[2];
    };
    class recursive_timed_mutex {
    public:
        recursive_timed_mutex() { state_[0] = 0; state_[1] = 0; }
        recursive_timed_mutex(const recursive_timed_mutex&) = delete;
        recursive_timed_mutex& operator=(const recursive_timed_mutex&) = delete;
        void lock() { __cppi_lock(state_, 1, -1); }
        bool try_lock() { return __cppi_lock(state_, 1, 0); }
        template <class R, class P>
        bool try_lock_for(const chrono::duration<R, P>& time) { return __cppi_lock(state_, 1, chrono::__wait(time)); }
        template <class C, class D>
        bool try_lock_until(const chrono::time_point<C, D>& moment) { return try_lock_for(moment - C::now()); }
        void unlock() { __cppi_unlock(state_, 1); }

    private:
        long state_[2];
    };
    class shared_timed_mutex {
    public:
        shared_timed_mutex() { state_[0] = 0; state_[1] = 0; }
        shared_timed_mutex(const shared_timed_mutex&) = delete;
        shared_timed_mutex& operator=(const shared_timed_mutex&) = delete;
        void lock() { __cppi_lock(state_, 0, -1); }
        bool try_lock() { return __cppi_lock(state_, 0, 0); }
        template <class R, class P>
        bool try_lock_for(const chrono::duration<R, P>& time) { return __cppi_lock(state_, 0, chrono::__wait(time)); }
        template <class C, class D>
        bool try_lock_until(const chrono::time_point<C, D>& moment) { return try_lock_for(moment - C::now()); }
        void unlock() { __cppi_unlock(state_, 0); }
        void lock_shared() { __cppi_lock(state_, 2, -1); }
        bool try_lock_shared() { return __cppi_lock(state_, 2, 0); }
        template <class R, class P>
        bool try_lock_shared_for(const chrono::duration<R, P>& time) {
            return __cppi_lock(state_, 2, chrono::__wait(time));
        }
        void unlock_shared() { __cppi_unlock(state_, 2); }

    private:
        long state_[2];
    };
    class shared_mutex {
    public:
        shared_mutex() { state_[0] = 0; state_[1] = 0; }
        shared_mutex(const shared_mutex&) = delete;
        shared_mutex& operator=(const shared_mutex&) = delete;
        void lock() { __cppi_lock(state_, 0, -1); }
        bool try_lock() { return __cppi_lock(state_, 0, 0); }
        void unlock() { __cppi_unlock(state_, 0); }
        void lock_shared() { __cppi_lock(state_, 2, -1); }
        bool try_lock_shared() { return __cppi_lock(state_, 2, 0); }
        void unlock_shared() { __cppi_unlock(state_, 2); }

    private:
        long state_[2];
    };

    // Several locks at once, without the deadlock of taking them in a different order.
    template <class A, class B>
    void lock(A& a, B& b) {
        while (true) {
            a.lock();
            if (b.try_lock()) {
                return;
            }
            a.unlock();
            b.lock();  // it goes on with the one that was taken
            if (a.try_lock()) {
                return;
            }
            b.unlock();
        }
    }
    template <class A, class B, class C>
    void lock(A& a, B& b, C& c) {
        while (true) {
            lock(a, b);
            if (c.try_lock()) {
                return;
            }
            a.unlock();
            b.unlock();
            c.lock();
            if (a.try_lock()) {
                if (b.try_lock()) {
                    return;
                }
                a.unlock();
            }
            c.unlock();
        }
    }
    // -1 if it took all of them, or else the place of the one that was taken.
    template <class A, class B>
    int try_lock(A& a, B& b) {
        if (!a.try_lock()) {
            return 0;
        }
        if (!b.try_lock()) {
            a.unlock();
            return 1;
        }
        return -1;
    }
    template <class A, class B, class C>
    int try_lock(A& a, B& b, C& c) {
        const int taken = try_lock(a, b);
        if (taken >= 0) {
            return taken;
        }
        if (!c.try_lock()) {
            a.unlock();
            b.unlock();
            return 2;
        }
        return -1;
    }

    template <class M>
    class lock_guard {
    public:
        using mutex_type = M;
        explicit lock_guard(M& m) : m_(&m) { m.lock(); }
        lock_guard(M& m, adopt_lock_t) : m_(&m) {}
        lock_guard(const lock_guard<M>&) = delete;
        lock_guard<M>& operator=(const lock_guard<M>&) = delete;
        ~lock_guard() { m_->unlock(); }

    private:
        M* m_;
    };

    struct __no_mutex {
        void lock() {}
        bool try_lock() { return true; }
        void unlock() {}
    };
    template <class A = __no_mutex, class B = __no_mutex, class C = __no_mutex>
    class scoped_lock {
    public:
        scoped_lock() : a_(0), b_(0), c_(0) {}
        explicit scoped_lock(A& a) : a_(&a), b_(0), c_(0) { a.lock(); }
        scoped_lock(A& a, B& b) : a_(&a), b_(&b), c_(0) { std::lock(a, b); }
        scoped_lock(A& a, B& b, C& c) : a_(&a), b_(&b), c_(&c) { std::lock(a, b, c); }
        scoped_lock(adopt_lock_t, A& a) : a_(&a), b_(0), c_(0) {}
        scoped_lock(adopt_lock_t, A& a, B& b) : a_(&a), b_(&b), c_(0) {}
        scoped_lock(const scoped_lock<A, B, C>&) = delete;
        scoped_lock<A, B, C>& operator=(const scoped_lock<A, B, C>&) = delete;
        ~scoped_lock() {
            if (a_ != 0) {
                a_->unlock();
            }
            if (b_ != 0) {
                b_->unlock();
            }
            if (c_ != 0) {
                c_->unlock();
            }
        }

    private:
        A* a_;
        B* b_;
        C* c_;
    };

    template <class M>
    class unique_lock {
    public:
        using mutex_type = M;
        unique_lock() : m_(0), owns_(false) {}
        explicit unique_lock(M& m) : m_(&m), owns_(true) { m.lock(); }
        unique_lock(M& m, defer_lock_t) : m_(&m), owns_(false) {}
        unique_lock(M& m, try_to_lock_t) : m_(&m), owns_(m.try_lock()) {}
        unique_lock(M& m, adopt_lock_t) : m_(&m), owns_(true) {}
        template <class R, class P>
        unique_lock(M& m, const chrono::duration<R, P>& time) : m_(&m), owns_(m.try_lock_for(time)) {}
        unique_lock(const unique_lock<M>&) = delete;
        unique_lock<M>& operator=(const unique_lock<M>&) = delete;
        unique_lock(unique_lock<M>&& other) : m_(other.m_), owns_(other.owns_) { other.release(); }
        unique_lock<M>& operator=(unique_lock<M>&& other) {
            if (owns_) {
                m_->unlock();
            }
            m_ = other.m_;
            owns_ = other.owns_;
            other.release();
            return *this;
        }
        ~unique_lock() {
            if (owns_) {
                m_->unlock();
            }
        }

        void lock() {
            check();
            m_->lock();
            owns_ = true;
        }
        bool try_lock() {
            check();
            owns_ = m_->try_lock();
            return owns_;
        }
        template <class R, class P>
        bool try_lock_for(const chrono::duration<R, P>& time) {
            check();
            owns_ = m_->try_lock_for(time);
            return owns_;
        }
        template <class C, class D>
        bool try_lock_until(const chrono::time_point<C, D>& moment) { return try_lock_for(moment - C::now()); }
        void unlock() {
            if (!owns_) {
                throw system_error(errc::operation_not_permitted);
            }
            m_->unlock();
            owns_ = false;
        }
        void swap(unique_lock<M>& other) {
            M* m = m_;
            const bool owns = owns_;
            m_ = other.m_;
            owns_ = other.owns_;
            other.m_ = m;
            other.owns_ = owns;
        }
        M* release() {
            M* m = m_;
            m_ = 0;
            owns_ = false;
            return m;
        }
        M* mutex() const { return m_; }
        bool owns_lock() const { return owns_; }
        explicit operator bool() const { return owns_; }

    private:
        void check() const {
            if (m_ == 0) {
                throw system_error(errc::operation_not_permitted);
            }
            if (owns_) {
                throw system_error(errc::resource_deadlock_would_occur);
            }
        }
        M* m_;
        bool owns_;
    };

    template <class M>
    class shared_lock {
    public:
        using mutex_type = M;
        shared_lock() : m_(0), owns_(false) {}
        explicit shared_lock(M& m) : m_(&m), owns_(true) { m.lock_shared(); }
        shared_lock(M& m, defer_lock_t) : m_(&m), owns_(false) {}
        shared_lock(M& m, try_to_lock_t) : m_(&m), owns_(m.try_lock_shared()) {}
        shared_lock(M& m, adopt_lock_t) : m_(&m), owns_(true) {}
        shared_lock(const shared_lock<M>&) = delete;
        shared_lock<M>& operator=(const shared_lock<M>&) = delete;
        shared_lock(shared_lock<M>&& other) : m_(other.m_), owns_(other.owns_) { other.release(); }
        shared_lock<M>& operator=(shared_lock<M>&& other) {
            if (owns_) {
                m_->unlock_shared();
            }
            m_ = other.m_;
            owns_ = other.owns_;
            other.release();
            return *this;
        }
        ~shared_lock() {
            if (owns_) {
                m_->unlock_shared();
            }
        }

        void lock() {
            check();
            m_->lock_shared();
            owns_ = true;
        }
        bool try_lock() {
            check();
            owns_ = m_->try_lock_shared();
            return owns_;
        }
        void unlock() {
            if (!owns_) {
                throw system_error(errc::operation_not_permitted);
            }
            m_->unlock_shared();
            owns_ = false;
        }
        M* release() {
            M* m = m_;
            m_ = 0;
            owns_ = false;
            return m;
        }
        M* mutex() const { return m_; }
        bool owns_lock() const { return owns_; }
        explicit operator bool() const { return owns_; }

    private:
        void check() const {
            if (m_ == 0) {
                throw system_error(errc::operation_not_permitted);
            }
            if (owns_) {
                throw system_error(errc::resource_deadlock_would_occur);
            }
        }
        M* m_;
        bool owns_;
    };

    class once_flag {
    public:
        once_flag() : __done(false) {}
        once_flag(const once_flag&) = delete;
        once_flag& operator=(const once_flag&) = delete;
        mutex __running;
        bool __done;
    };
    template <class F>
    void call_once(once_flag& flag, F f) {
        lock_guard<mutex> lock(flag.__running);
        if (!flag.__done) {
            __cppi_invoke(f);
            flag.__done = true;
        }
    }
    template <class F, class A>
    void call_once(once_flag& flag, F f, A a) {
        lock_guard<mutex> lock(flag.__running);
        if (!flag.__done) {
            __cppi_invoke(f, std::move(a));
            flag.__done = true;
        }
    }
    template <class F, class A, class B>
    void call_once(once_flag& flag, F f, A a, B b) {
        lock_guard<mutex> lock(flag.__running);
        if (!flag.__done) {
            __cppi_invoke(f, std::move(a), std::move(b));
            flag.__done = true;
        }
    }

    // --- Notifications ---------------------------------------------------------------------------

    enum class cv_status { no_timeout, timeout };

    class condition_variable_any {
    public:
        condition_variable_any() : waiting_(0) {}
        condition_variable_any(const condition_variable_any&) = delete;
        condition_variable_any& operator=(const condition_variable_any&) = delete;
        void notify_one() { __cppi_notify(&waiting_, false); }
        void notify_all() { __cppi_notify(&waiting_, true); }

        template <class L>
        void wait(L& lock) {
            lock.unlock();
            __cppi_wait(&waiting_, -1);
            lock.lock();
        }
        template <class L, class F>
        void wait(L& lock, F ready) {
            while (!ready()) {
                wait(lock);
            }
        }
        template <class L, class R, class P>
        cv_status wait_for(L& lock, const chrono::duration<R, P>& time) {
            lock.unlock();
            const bool notified = __cppi_wait(&waiting_, chrono::__wait(time));
            lock.lock();
            return notified ? cv_status::no_timeout : cv_status::timeout;
        }
        template <class L, class R, class P, class F>
        bool wait_for(L& lock, const chrono::duration<R, P>& time, F ready) {
            return wait_until(lock, chrono::steady_clock::now() + time, std::move(ready));
        }
        template <class L, class C, class D>
        cv_status wait_until(L& lock, const chrono::time_point<C, D>& moment) {
            return wait_for(lock, moment - C::now());
        }
        template <class L, class C, class D, class F>
        bool wait_until(L& lock, const chrono::time_point<C, D>& moment, F ready) {
            while (!ready()) {
                if (wait_until(lock, moment) == cv_status::timeout) {
                    return ready();
                }
            }
            return true;
        }

    private:
        long waiting_;  // its address tells who waits for what
    };
    class condition_variable : public condition_variable_any {};

    // --- Semaphores, latches and barriers (C++20) -------------------------------------------------

    template <long Most = 1000000000>
    class counting_semaphore {
    public:
        explicit counting_semaphore(long count) : count_(count) {}
        counting_semaphore(const counting_semaphore<Most>&) = delete;
        counting_semaphore<Most>& operator=(const counting_semaphore<Most>&) = delete;
        static constexpr long max() { return Most; }
        void release(long n = 1) {
            count_.fetch_add(n);
            count_.notify_all();
        }
        bool try_acquire() {
            if (count_.load() <= 0) {
                return false;
            }
            count_.fetch_sub(1);
            return true;
        }
        void acquire() {
            while (!try_acquire()) {
                count_.wait(0);
            }
        }
        template <class R, class P>
        bool try_acquire_for(const chrono::duration<R, P>& time) {
            return try_acquire_until(chrono::steady_clock::now() + time);
        }
        template <class C, class D>
        bool try_acquire_until(const chrono::time_point<C, D>& moment) {
            while (!try_acquire()) {
                if (!count_.__wait_for(0, chrono::__wait(moment - C::now()))) {
                    return false;
                }
            }
            return true;
        }

    private:
        atomic<long> count_;
    };
    using binary_semaphore = counting_semaphore<1>;

    class latch {
    public:
        explicit latch(long count) : left_(count) {}
        latch(const latch&) = delete;
        latch& operator=(const latch&) = delete;
        void count_down(long n = 1) {
            if (left_.fetch_sub(n) == n) {
                left_.notify_all();
            }
        }
        bool try_wait() const { return left_.load() == 0; }
        void wait() const {
            while (!try_wait()) {
                left_.wait(left_.load());
            }
        }
        void arrive_and_wait(long n = 1) {
            count_down(n);
            wait();
        }

    private:
        atomic<long> left_;
    };

    struct __nothing {
        void operator()() {}
    };
    template <class F = __nothing>
    class barrier {
    public:
        explicit barrier(long count) : expected_(count), left_(count), round_(0) {}
        barrier(long count, F done) : expected_(count), left_(count), round_(0), done_(std::move(done)) {}
        barrier(const barrier<F>&) = delete;
        barrier<F>& operator=(const barrier<F>&) = delete;
        void arrive_and_wait() {
            const long round = round_.load();
            if (!arrive()) {
                round_.wait(round);
            }
        }
        void arrive_and_drop() {
            expected_.fetch_sub(1);
            arrive();
        }

    private:
        // True for the last one, which opens the barrier.
        bool arrive() {
            if (left_.fetch_sub(1) != 1) {
                return false;
            }
            done_();
            left_.store(expected_.load());
            round_.fetch_add(1);
            round_.notify_all();
            return true;
        }
        atomic<long> expected_;
        atomic<long> left_;
        atomic<long> round_;
        F done_;
    };

    // --- std::jthread (C++20) ---------------------------------------------------------------------

    class stop_token {
    public:
        stop_token() {}
        explicit stop_token(const shared_ptr<atomic<bool>>& asked) : asked_(asked) {}
        bool stop_requested() const { return asked_ && asked_->load(); }
        bool stop_possible() const { return static_cast<bool>(asked_); }

    private:
        shared_ptr<atomic<bool>> asked_;
    };
    class stop_source {
    public:
        stop_source() : asked_(new atomic<bool>(false)) {}
        stop_token get_token() const { return stop_token(asked_); }
        bool stop_requested() const { return asked_->load(); }
        bool stop_possible() const { return true; }
        bool request_stop() { return !asked_->exchange(true); }

    private:
        shared_ptr<atomic<bool>> asked_;
    };

    class jthread {
    public:
        using id = __thread_id;

        jthread() {}
        template <class F>
            requires (!__cppi_is_same<F, jthread>())
        explicit jthread(F f) {
            if constexpr (requires(stop_token stop) { f(stop); }) {
                thread_ = thread(std::move(f), stop_.get_token());
            } else {
                thread_ = thread(std::move(f));
            }
        }
        template <class F, class A>
        explicit jthread(F f, A a) {
            if constexpr (requires(stop_token stop) { f(stop, std::move(a)); }) {
                thread_ = thread(std::move(f), stop_.get_token(), std::move(a));
            } else {
                thread_ = thread(std::move(f), std::move(a));
            }
        }
        template <class F, class A, class B>
        explicit jthread(F f, A a, B b) {
            if constexpr (requires(stop_token stop) { f(stop, std::move(a), std::move(b)); }) {
                thread_ = thread(std::move(f), stop_.get_token(), std::move(a), std::move(b));
            } else {
                thread_ = thread(std::move(f), std::move(a), std::move(b));
            }
        }
        template <class F, class A, class B, class C>
        explicit jthread(F f, A a, B b, C c) {
            if constexpr (requires(stop_token stop) { f(stop, std::move(a), std::move(b), std::move(c)); }) {
                thread_ = thread(std::move(f), stop_.get_token(), std::move(a), std::move(b), std::move(c));
            } else {
                thread_ = thread(std::move(f), std::move(a), std::move(b), std::move(c));
            }
        }
        jthread(const jthread&) = delete;
        jthread& operator=(const jthread&) = delete;
        jthread(jthread&& other) : stop_(other.stop_), thread_(std::move(other.thread_)) {}
        jthread& operator=(jthread&& other) {
            __end();
            stop_ = other.stop_;
            thread_ = std::move(other.thread_);
            return *this;
        }
        ~jthread() { __end(); }

        bool joinable() const { return thread_.joinable(); }
        void join() { thread_.join(); }
        void detach() { thread_.detach(); }
        void swap(jthread& other) {
            thread_.swap(other.thread_);
            stop_source mine = stop_;
            stop_ = other.stop_;
            other.stop_ = mine;
        }
        __thread_id get_id() const { return thread_.get_id(); }
        stop_source get_stop_source() { return stop_; }
        stop_token get_stop_token() const { return stop_.get_token(); }
        bool request_stop() { return stop_.request_stop(); }
        static unsigned int hardware_concurrency() { return thread::hardware_concurrency(); }

    private:
        void __end() {
            if (thread_.joinable()) {
                stop_.request_stop();
                thread_.join();
            }
        }
        stop_source stop_;
        thread thread_;
    };
}
)cppi";

bool is_word(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

}  // namespace

std::string_view Prelude::concurrency() noexcept {
    return kSource;
}

bool Prelude::needs_concurrency(std::string_view source) noexcept {
    for (std::size_t begin = 0; begin < source.size();) {
        if (!is_word(source[begin])) {
            ++begin;
            continue;
        }
        std::size_t end = begin;
        while (end < source.size() && is_word(source[end])) {
            ++end;
        }
        const std::string_view word = source.substr(begin, end - begin);
        // Whole words; the families that share a beginning or an end (atomic_int, memory_order_relaxed,
        // recursive_mutex, binary_semaphore, defer_lock_t); and the literals of <chrono>: 100ms, 2h, 5min.
        const bool duration = std::isdigit(static_cast<unsigned char>(word.front())) != 0 &&
                              std::string_view("hns").find(word.back()) != std::string_view::npos;
        if (duration || std::ranges::binary_search(kWords, word) || word.starts_with("atomic_") ||
            word.starts_with("memory_order_") || word.starts_with("condition_variable") || word.ends_with("_mutex") ||
            word.ends_with("_semaphore") || word.ends_with("_lock_t")) {
            return true;
        }
        begin = end;
    }
    return false;
}

}  // namespace cppi::library
