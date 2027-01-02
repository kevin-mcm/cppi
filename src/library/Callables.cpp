/// @file Callables.cpp
/// @brief The part of the library about what can be called: std::function, std::invoke, std::ref.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "bad_function_call",
    "cref",
    "function",
    "invoke",
    "ref",
    "reference_wrapper",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    class bad_function_call : public exception {
    public:
        bad_function_call() : exception("bad function call") {}
    };

    // --- std::invoke (C++17) -----------------------------------------------------------------
    // __cppi_invoke(f, a...) calls f(a...) and, when f is `&Class::function`, a.f(...) or a->f(...).
    template <class F, class... Args>
    auto invoke(F f, Args&&... args) {
        return __cppi_invoke(f, std::forward<Args>(args)...);
    }

    // --- std::function (C++11) ---------------------------------------------------------------
    // `std::function<int(int)>` is __function<int, int> (the compiler maps the
    // function type). It owns a copy of the callable behind an abstract base,
    // so any function, lambda or function object with the right call works.
    template <class R, class... Args>
    struct __callable_base {
        virtual ~__callable_base() {}
        virtual R __call(Args... args) = 0;
        virtual __callable_base<R, Args...>* __clone() const = 0;
    };
    template <class F, class R, class... Args>
    struct __callable : __callable_base<R, Args...> {
        F __f;
        __callable(const F& f) : __f(f) {}
        R __call(Args... args) override { return __cppi_invoke(__f, std::forward<Args>(args)...); }
        __callable_base<R, Args...>* __clone() const override { return new __callable<F, R, Args...>(__f); }
    };
    template <class R, class... Args>
    class __function {
    public:
        typedef R result_type;

        __function() : __target(0) {}
        __function(nullptr_t) : __target(0) {}
        template <class F>
        __function(F f) : __target(new __callable<F, R, Args...>(f)) {}
        __function(const __function<R, Args...>& other) : __target(other.__target ? other.__target->__clone() : 0) {}
        __function(__function<R, Args...>&& other) : __target(other.__target) { other.__target = 0; }
        ~__function() { delete __target; }
        __function<R, Args...>& operator=(const __function<R, Args...>& other) {
            if (this != &other) {
                delete __target;
                __target = other.__target ? other.__target->__clone() : 0;
            }
            return *this;
        }
        __function<R, Args...>& operator=(__function<R, Args...>&& other) {
            if (this != &other) {
                delete __target;
                __target = other.__target;
                other.__target = 0;
            }
            return *this;
        }
        explicit operator bool() const { return __target != 0; }
        R operator()(Args... args) const {
            if (__target == 0) {
                throw bad_function_call();
            }
            return __target->__call(std::forward<Args>(args)...);
        }

    private:
        __callable_base<R, Args...>* __target;
    };
    template <class R, class... Args>
    bool operator==(const __function<R, Args...>& f, nullptr_t) { return !f; }
    template <class R, class... Args>
    bool operator!=(const __function<R, Args...>& f, nullptr_t) { return static_cast<bool>(f); }
    template <class T>
    class function;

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
}
)cppi";

}  // namespace

LibraryPart LibraryParts::callables() noexcept {
    return {LibraryPart::Topic::Callables, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
