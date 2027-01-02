/// @file Anything.cpp
/// @brief The part of the library about std::any.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "any",
    "any_cast",
    "bad_any_cast",
    "make_any",
});

constexpr auto kUses = std::to_array<LibraryPart::Topic>({LibraryPart::Topic::Types});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::any (C++17): a value of any type that can be copied ---------------------------

    struct __any_value {
        virtual ~__any_value() {}
        virtual __any_value* copy() const = 0;
    };
    template <class T>
    struct __any_of : __any_value {
        T held;
        template <class... Args>
        explicit __any_of(Args&&... args) : held(std::forward<Args>(args)...) {}
        __any_value* copy() const override { return new __any_of<T>(held); }
    };

    class bad_any_cast : public bad_cast {
    public:
        const char* what() const override { return "bad any_cast"; }
    };

    class any {
    public:
        any() : value_(0) {}
        any(const any& other) : value_(other.value_ == 0 ? 0 : other.value_->copy()) {}
        any(any&& other) : value_(other.value_) { other.value_ = 0; }
        template <class T>
            requires(!__cppi_is_same<T, any>())
        any(T value) : value_(new __any_of<T>(std::move(value))) {}
        ~any() { delete value_; }
        any& operator=(const any& other) {
            any(other).swap(*this);
            return *this;
        }
        any& operator=(any&& other) {
            any(std::move(other)).swap(*this);
            return *this;
        }
        template <class T>
            requires(!__cppi_is_same<T, any>())
        any& operator=(T value) {
            any(std::move(value)).swap(*this);
            return *this;
        }
        template <class T, class... Args>
        T& emplace(Args&&... args) {
            __any_of<T>* made = new __any_of<T>(std::forward<Args>(args)...);
            delete value_;
            value_ = made;
            return made->held;
        }
        bool has_value() const { return value_ != 0; }
        void reset() {
            delete value_;
            value_ = 0;
        }
        void swap(any& other) { std::swap(value_, other.value_); }

        template <class T>
        T* __find() const {
            __any_of<T>* found = dynamic_cast<__any_of<T>*>(value_);
            return found == 0 ? 0 : &found->held;
        }

    private:
        __any_value* value_;
    };

    template <class T, class... Args>
    any make_any(Args&&... args) {
        any out;
        out.emplace<T>(std::forward<Args>(args)...);
        return out;
    }
    template <class T>
    T any_cast(const any& from) {
        const remove_cvref_t<T>* found = from.__find<remove_cvref_t<T>>();
        if (found == 0) {
            throw bad_any_cast();
        }
        return *found;
    }
    template <class T>
    T any_cast(any& from) {
        remove_cvref_t<T>* found = from.__find<remove_cvref_t<T>>();
        if (found == 0) {
            throw bad_any_cast();
        }
        return *found;
    }
    template <class T>
    T any_cast(any&& from) {
        remove_cvref_t<T>* found = from.__find<remove_cvref_t<T>>();
        if (found == 0) {
            throw bad_any_cast();
        }
        return std::move(*found);
    }
    template <class T>
    T* any_cast(any* from) {
        return from == 0 ? 0 : from->__find<T>();
    }
    template <class T>
    const T* any_cast(const any* from) {
        return from == 0 ? 0 : from->__find<T>();
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::anything() noexcept {
    return {LibraryPart::Topic::Anything, kSource, kNames, nullptr, kUses};
}

}  // namespace cppi::library
