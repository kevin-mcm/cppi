/// @file Pointers.cpp
/// @brief The part of the library about smart pointers: std::unique_ptr, std::shared_ptr, std::weak_ptr.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "bad_weak_ptr",
    "make_shared",
    "make_unique",
    "shared_ptr",
    "unique_ptr",
    "weak_ptr",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- Smart pointers (C++11) ----------------------------------------------------------

    template <class T>
    class unique_ptr {
    public:
        using element_type = T;
        using pointer = T*;
        typedef void __owner;

        unique_ptr() : p_(0) {}
        unique_ptr(nullptr_t) : p_(0) {}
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
                reset(other.release());
            }
            return *this;
        }
        unique_ptr<T>& operator=(nullptr_t) {
            reset();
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
        void reset(T* p = 0) {
            T* before = p_;
            p_ = p;
            delete before;
        }
        void swap(unique_ptr<T>& other) { std::swap(p_, other.p_); }
        explicit operator bool() const { return p_ != 0; }

    private:
        T* p_;
    };

    template <class T, class... Args>
    unique_ptr<T> make_unique(Args&&... args) {
        return unique_ptr<T>(new T(std::forward<Args>(args)...));
    }

    // How many shared_ptr own an object, and how many weak_ptr know about it (one more while somebody owns it).
    struct __owners {
        int shared;
        int weak;
        void leave() {
            if (__cppi_count_add(&weak, -1) == 0) {
                delete this;
            }
        }
    };

    class bad_weak_ptr : public exception {
    public:
        bad_weak_ptr() : exception("bad_weak_ptr") {}
    };

    template <class T>
    class weak_ptr;

    template <class T>
    class shared_ptr {
    public:
        using element_type = T;
        typedef void __owner;

        shared_ptr() : p_(0), count_(0) {}
        shared_ptr(nullptr_t) : p_(0), count_(0) {}
        explicit shared_ptr(T* p) : p_(p), count_(new __owners{1, 1}) {}
        shared_ptr(const shared_ptr<T>& other) : p_(other.p_), count_(other.count_) { join(); }
        shared_ptr(shared_ptr<T>&& other) : p_(other.p_), count_(other.count_) { other.forget(); }
        template <class U>
            requires(__cppi_is_convertible<U*, T*>())
        shared_ptr(const shared_ptr<U>& other) : p_(other.p_), count_(other.count_) { join(); }
        template <class U>
            requires(__cppi_is_convertible<U*, T*>())
        shared_ptr(shared_ptr<U>&& other) : p_(other.p_), count_(other.count_) { other.forget(); }
        template <class U>
            requires(__cppi_is_convertible<U*, T*>())
        shared_ptr(unique_ptr<U>&& other) : p_(other.get()), count_(other ? new __owners{1, 1} : 0) { other.release(); }
        template <class U>
            requires(__cppi_is_convertible<U*, T*>())
        explicit shared_ptr(const weak_ptr<U>& other) : p_(other.p_), count_(other.count_) {
            if (count_ == 0 || !__cppi_count_join(&count_->shared)) {
                count_ = 0;
                throw bad_weak_ptr();
            }
        }
        ~shared_ptr() { drop(); }
        shared_ptr<T>& operator=(const shared_ptr<T>& other) {
            shared_ptr<T>(other).swap(*this);
            return *this;
        }
        shared_ptr<T>& operator=(shared_ptr<T>&& other) {
            shared_ptr<T>(std::move(other)).swap(*this);
            return *this;
        }
        shared_ptr<T>& operator=(nullptr_t) {
            reset();
            return *this;
        }
        T& operator*() const { return *p_; }
        T* operator->() const { return p_; }
        T* get() const { return p_; }
        int use_count() const { return count_ == 0 ? 0 : __cppi_count_add(&count_->shared, 0); }
        void reset() {
            drop();
            forget();
        }
        void reset(T* p) { shared_ptr<T>(p).swap(*this); }
        void swap(shared_ptr<T>& other) {
            std::swap(p_, other.p_);
            std::swap(count_, other.count_);
        }
        explicit operator bool() const { return p_ != 0; }

    private:
        void join() {
            if (count_ != 0) {
                __cppi_count_add(&count_->shared, 1);
            }
        }
        void drop() {
            if (count_ != 0 && __cppi_count_add(&count_->shared, -1) == 0) {
                delete p_;
                count_->leave();
            }
        }
        void forget() {
            p_ = 0;
            count_ = 0;
        }
        template <class U>
        friend class shared_ptr;
        template <class U>
        friend class weak_ptr;
        T* p_;
        __owners* count_;
    };

    template <class T, class... Args>
    shared_ptr<T> make_shared(Args&&... args) {
        return shared_ptr<T>(new T(std::forward<Args>(args)...));
    }

    template <class T>
    class weak_ptr {
    public:
        using element_type = T;

        weak_ptr() : p_(0), count_(0) {}
        weak_ptr(const weak_ptr<T>& other) : p_(other.p_), count_(other.count_) { join(); }
        weak_ptr(weak_ptr<T>&& other) : p_(other.p_), count_(other.count_) { other.forget(); }
        template <class U>
            requires(__cppi_is_convertible<U*, T*>())
        weak_ptr(const shared_ptr<U>& owner) : p_(owner.p_), count_(owner.count_) { join(); }
        ~weak_ptr() { drop(); }
        weak_ptr<T>& operator=(const weak_ptr<T>& other) {
            weak_ptr<T>(other).swap(*this);
            return *this;
        }
        weak_ptr<T>& operator=(weak_ptr<T>&& other) {
            weak_ptr<T>(std::move(other)).swap(*this);
            return *this;
        }
        int use_count() const { return count_ == 0 ? 0 : __cppi_count_add(&count_->shared, 0); }
        bool expired() const { return use_count() == 0; }
        shared_ptr<T> lock() const {
            shared_ptr<T> out;
            if (count_ != 0 && __cppi_count_join(&count_->shared)) {
                out.p_ = p_;
                out.count_ = count_;
            }
            return out;
        }
        void reset() {
            drop();
            forget();
        }
        void swap(weak_ptr<T>& other) {
            std::swap(p_, other.p_);
            std::swap(count_, other.count_);
        }

    private:
        void join() {
            if (count_ != 0) {
                __cppi_count_add(&count_->weak, 1);
            }
        }
        void drop() {
            if (count_ != 0) {
                count_->leave();
            }
        }
        void forget() {
            p_ = 0;
            count_ = 0;
        }
        template <class U>
        friend class shared_ptr;
        template <class U>
        friend class weak_ptr;
        T* p_;
        __owners* count_;
    };

    // Two of them are equal if they point to the same object.
    template <class P>
    concept __owns = requires { typename P::__owner; };
    template <__owns A, __owns B>
    bool operator==(const A& a, const B& b) { return a.get() == b.get(); }
    template <__owns A, __owns B>
    bool operator!=(const A& a, const B& b) { return a.get() != b.get(); }
    template <__owns A>
    bool operator<(const A& a, const A& b) { return a.get() < b.get(); }
    template <__owns A>
    bool operator==(const A& a, nullptr_t) { return a.get() == 0; }
    template <__owns A>
    bool operator!=(const A& a, nullptr_t) { return a.get() != 0; }
    template <__owns A>
    bool operator==(nullptr_t, const A& a) { return a.get() == 0; }
    template <__owns A>
    bool operator!=(nullptr_t, const A& a) { return a.get() != 0; }
    template <__owns A>
    ostream& operator<<(ostream& os, const A& a) { return os << static_cast<const void*>(a.get()); }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::pointers() noexcept {
    return {LibraryPart::Topic::Pointers, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
