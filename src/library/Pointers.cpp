/// @file Pointers.cpp
/// @brief The part of the library about smart pointers: std::unique_ptr, std::shared_ptr....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "make_shared",
    "make_unique",
    "shared_ptr",
    "unique_ptr",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- Smart pointers (C++11) ----------------------------------------------------------

    template <class T>
    class unique_ptr {
    public:
        unique_ptr() : p_(0) {}
        explicit unique_ptr(T* p) : p_(p) {}
        unique_ptr(const unique_ptr<T>& other) = delete;
        unique_ptr(unique_ptr<T>&& other) : p_(other.p_) { other.p_ = 0; }
        template <class U>
            requires(__cppi_is_convertible<U*, T*>())
        unique_ptr(unique_ptr<U>&& other) : p_(other.release()) {}
        ~unique_ptr() { delete p_; }
        unique_ptr<T>& operator=(const unique_ptr<T>& other) = delete;
        unique_ptr<T>& operator=(unique_ptr<T>&& other) {
            if (this != &other) {
                delete p_;
                p_ = other.p_;
                other.p_ = 0;
            }
            return *this;
        }
        T& operator*() const { return *p_; }
        T* operator->() const { return p_; }
        T* get() const { return p_; }
        T* release() {
            T* out = p_;
            p_ = 0;
            return out;
        }
        void reset() {
            delete p_;
            p_ = 0;
        }
        void reset(T* p) {
            delete p_;
            p_ = p;
        }
        explicit operator bool() const { return p_ != 0; }

    private:
        T* p_;
    };

    template <class T>
    unique_ptr<T> make_unique() {
        return unique_ptr<T>(new T());
    }
    template <class T, class A>
    unique_ptr<T> make_unique(A a) {
        return unique_ptr<T>(new T(a));
    }
    template <class T, class A, class B>
    unique_ptr<T> make_unique(A a, B b) {
        return unique_ptr<T>(new T(a, b));
    }
    template <class T, class A, class B, class C>
    unique_ptr<T> make_unique(A a, B b, C c) {
        return unique_ptr<T>(new T(a, b, c));
    }

    template <class T>
    class shared_ptr {
    public:
        shared_ptr() : p_(0), count_(0) {}
        explicit shared_ptr(T* p) : p_(p), count_(new int(1)) {}
        shared_ptr(const shared_ptr<T>& other) : p_(other.p_), count_(other.count_) {
            if (count_ != 0) {
                __cppi_count_add(count_, 1);
            }
        }
        template <class U>
            requires(__cppi_is_convertible<U*, T*>())
        shared_ptr(const shared_ptr<U>& other) : p_(other.p_), count_(other.count_) {
            if (count_ != 0) {
                __cppi_count_add(count_, 1);
            }
        }
        ~shared_ptr() { drop(); }
        shared_ptr<T>& operator=(const shared_ptr<T>& other) {
            if (this != &other) {
                drop();
                p_ = other.p_;
                count_ = other.count_;
                if (count_ != 0) {
                    __cppi_count_add(count_, 1);
                }
            }
            return *this;
        }
        T& operator*() const { return *p_; }
        T* operator->() const { return p_; }
        T* get() const { return p_; }
        int use_count() const { return count_ == 0 ? 0 : __cppi_count_add(count_, 0); }
        void reset() {
            drop();
            p_ = 0;
            count_ = 0;
        }
        explicit operator bool() const { return p_ != 0; }

    private:
        void drop() {
            if (count_ != 0 && __cppi_count_add(count_, -1) == 0) {
                delete p_;
                delete count_;
            }
        }
        template <class U>
        friend class shared_ptr;
        T* p_;
        int* count_;
    };

    template <class T>
    shared_ptr<T> make_shared() {
        return shared_ptr<T>(new T());
    }
    template <class T, class A>
    shared_ptr<T> make_shared(A a) {
        return shared_ptr<T>(new T(a));
    }
    template <class T, class A, class B>
    shared_ptr<T> make_shared(A a, B b) {
        return shared_ptr<T>(new T(a, b));
    }
    template <class T, class A, class B, class C>
    shared_ptr<T> make_shared(A a, B b, C c) {
        return shared_ptr<T>(new T(a, b, c));
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::pointers() noexcept {
    return {LibraryPart::Topic::Pointers, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
