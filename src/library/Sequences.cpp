/// @file Sequences.cpp
/// @brief The part of the library about sequences: std::array, std::queue, std::stack....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "array",
    "priority_queue",
    "queue",
    "stack",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::array (C++11) --------------------------------------------------------------
    // An aggregate around a built-in array: `std::array<int, 3> a = {1, 2, 3};`
    // (brace elision), copied by value, indexed with E0503 out of range.
    template <class T, int N>
    struct array {
        typedef T value_type;
        typedef T* iterator;
        typedef const T* const_iterator;
        typedef int size_type;

        T __elems[N];

        int size() const { return N; }
        bool empty() const { return N == 0; }
        T& operator[](int i) {
            __cppi_check_index(i, N);
            return __elems[i];
        }
        const T& operator[](int i) const {
            __cppi_check_index(i, N);
            return __elems[i];
        }
        T& at(int i) {
            if (i < 0 || i >= N) {
                throw out_of_range("array::at: index out of range");
            }
            return __elems[i];
        }
        const T& at(int i) const {
            if (i < 0 || i >= N) {
                throw out_of_range("array::at: index out of range");
            }
            return __elems[i];
        }
        T& front() { return (*this)[0]; }
        T& back() { return (*this)[N - 1]; }
        const T& front() const { return (*this)[0]; }
        const T& back() const { return (*this)[N - 1]; }
        T* begin() { return __elems; }
        T* end() { return __elems + N; }
        const T* begin() const { return __elems; }
        const T* end() const { return __elems + N; }
        void fill(const T& value) {
            for (int i = 0; i < N; ++i) {
                __elems[i] = value;
            }
        }
    };

    // --- Container adaptors: std::queue, std::stack, std::priority_queue -----------------
    // front, back, top and pop on an empty adaptor are undefined in real C++;
    // here they stop with E0503 out-of-bounds, as vector::back does.

    // A ring buffer of constructed slots, so pop destroys the front at once
    // (as std::queue over std::deque does) and is O(1).
    template <class T>
    class queue {
    public:
        queue() : data_(0), head_(0), size_(0), capacity_(0) {}
        queue(const queue<T>& other) : data_(0), head_(0), size_(0), capacity_(0) {
            for (int i = 0; i < other.size_; ++i) {
                push(other.data_[(other.head_ + i) % other.capacity_]);
            }
        }
        ~queue() {
            while (size_ > 0) {
                pop();
            }
            __cppi_deallocate(data_);
        }
        queue<T>& operator=(const queue<T>& other) {
            if (this != &other) {
                while (size_ > 0) {
                    pop();
                }
                for (int i = 0; i < other.size_; ++i) {
                    push(other.data_[(other.head_ + i) % other.capacity_]);
                }
            }
            return *this;
        }
        queue(queue<T>&& other) : data_(other.data_), head_(other.head_), size_(other.size_), capacity_(other.capacity_) {
            other.release();
        }
        queue<T>& operator=(queue<T>&& other) {
            if (this != &other) {
                while (size_ > 0) {
                    pop();
                }
                __cppi_deallocate(data_);
                data_ = other.data_;
                head_ = other.head_;
                size_ = other.size_;
                capacity_ = other.capacity_;
                other.release();
            }
            return *this;
        }

        bool empty() const { return size_ == 0; }
        int size() const { return size_; }
        T& front() {
            __cppi_check_index(0, size_);
            return data_[head_];
        }
        const T& front() const {
            __cppi_check_index(0, size_);
            return data_[head_];
        }
        T& back() {
            __cppi_check_index(size_ - 1, size_);
            return data_[(head_ + size_ - 1) % capacity_];
        }
        const T& back() const {
            __cppi_check_index(size_ - 1, size_);
            return data_[(head_ + size_ - 1) % capacity_];
        }
        void push(const T& value) {
            T* storage = room();
            __cppi_construct(storage + place(storage), value);
            settle(storage);
        }
        void push(T&& value) {
            T* storage = room();
            __cppi_construct_moved(storage + place(storage), value);
            settle(storage);
        }
        template <class A>
        T& emplace(A&& a) {
            T* storage = room();
            __cppi_construct(storage + place(storage), std::forward<A>(a));
            settle(storage);
            return back();
        }
        template <class A, class B>
        T& emplace(A&& a, B&& b) {
            T* storage = room();
            __cppi_construct(storage + place(storage), std::forward<A>(a), std::forward<B>(b));
            settle(storage);
            return back();
        }
        template <class A, class B, class C>
        T& emplace(A&& a, B&& b, C&& c) {
            T* storage = room();
            __cppi_construct(storage + place(storage), std::forward<A>(a), std::forward<B>(b), std::forward<C>(c));
            settle(storage);
            return back();
        }
        template <class A, class B, class C, class D>
        T& emplace(A&& a, B&& b, C&& c, D&& d) {
            T* storage = room();
            __cppi_construct(storage + place(storage), std::forward<A>(a), std::forward<B>(b), std::forward<C>(c),
                             std::forward<D>(d));
            settle(storage);
            return back();
        }
        template <class A, class B, class C, class D, class E>
        T& emplace(A&& a, B&& b, C&& c, D&& d, E&& e) {
            T* storage = room();
            __cppi_construct(storage + place(storage), std::forward<A>(a), std::forward<B>(b), std::forward<C>(c),
                             std::forward<D>(d), std::forward<E>(e));
            settle(storage);
            return back();
        }
        template <class A, class B, class C, class D, class E, class F>
        T& emplace(A&& a, B&& b, C&& c, D&& d, E&& e, F&& f) {
            T* storage = room();
            __cppi_construct(storage + place(storage), std::forward<A>(a), std::forward<B>(b), std::forward<C>(c),
                             std::forward<D>(d), std::forward<E>(e), std::forward<F>(f));
            settle(storage);
            return back();
        }
        void pop() {
            __cppi_check_index(0, size_);
            __cppi_destroy(data_ + head_);
            head_ = (head_ + 1) % capacity_;
            --size_;
        }

    private:
        // As in std::vector: the new element is built before the old storage goes.
        T* room() const { return size_ < capacity_ ? data_ : __cppi_allocate<T>(capacity_ == 0 ? 4 : capacity_ * 2); }
        int place(const T* storage) const { return storage == data_ ? (head_ + size_) % capacity_ : size_; }
        void settle(T* storage) {
            if (storage != data_) {
                for (int i = 0; i < size_; ++i) {
                    __cppi_construct_moved(storage + i, data_[(head_ + i) % capacity_]);
                    __cppi_destroy(data_ + (head_ + i) % capacity_);
                }
                __cppi_deallocate(data_);
                data_ = storage;
                head_ = 0;
                capacity_ = capacity_ == 0 ? 4 : capacity_ * 2;
            }
            ++size_;
        }
        void release() {
            data_ = 0;
            head_ = 0;
            size_ = 0;
            capacity_ = 0;
        }

        T* data_;
        int head_;
        int size_;
        int capacity_;
    };

    template <class T>
    class stack {
    public:
        bool empty() const { return c_.empty(); }
        int size() const { return c_.size(); }
        T& top() { return c_.back(); }
        const T& top() const {
            __cppi_check_index(c_.size() - 1, c_.size());
            return c_[c_.size() - 1];
        }
        void push(const T& value) { c_.push_back(value); }
        void push(T&& value) { c_.push_back(std::move(value)); }
        template <class A>
        T& emplace(A&& a) {
            return c_.emplace_back(std::forward<A>(a));
        }
        template <class A, class B>
        T& emplace(A&& a, B&& b) {
            return c_.emplace_back(std::forward<A>(a), std::forward<B>(b));
        }
        template <class A, class B, class C>
        T& emplace(A&& a, B&& b, C&& c) {
            return c_.emplace_back(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c));
        }
        template <class A, class B, class C, class D>
        T& emplace(A&& a, B&& b, C&& c, D&& d) {
            return c_.emplace_back(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c), std::forward<D>(d));
        }
        template <class A, class B, class C, class D, class E>
        T& emplace(A&& a, B&& b, C&& c, D&& d, E&& e) {
            return c_.emplace_back(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c), std::forward<D>(d),
                                   std::forward<E>(e));
        }
        template <class A, class B, class C, class D, class E, class F>
        T& emplace(A&& a, B&& b, C&& c, D&& d, E&& e, F&& f) {
            return c_.emplace_back(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c), std::forward<D>(d),
                                   std::forward<E>(e), std::forward<F>(f));
        }
        void pop() { c_.pop_back(); }

    private:
        vector<T> c_;
    };

    // A binary heap: with less, the largest element is on top.
    template <class T, class Container = vector<T>, class Compare = less<T>>
    class priority_queue {
    public:
        bool empty() const { return c_.empty(); }
        int size() const { return c_.size(); }
        const T& top() const {
            __cppi_check_index(0, c_.size());
            return c_[0];
        }
        void push(const T& value) {
            c_.push_back(value);
            rise();
        }
        void push(T&& value) {
            c_.push_back(std::move(value));
            rise();
        }
        template <class A>
        void emplace(A&& a) {
            c_.emplace_back(std::forward<A>(a));
            rise();
        }
        template <class A, class B>
        void emplace(A&& a, B&& b) {
            c_.emplace_back(std::forward<A>(a), std::forward<B>(b));
            rise();
        }
        template <class A, class B, class C>
        void emplace(A&& a, B&& b, C&& c) {
            c_.emplace_back(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c));
            rise();
        }
        template <class A, class B, class C, class D>
        void emplace(A&& a, B&& b, C&& c, D&& d) {
            c_.emplace_back(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c), std::forward<D>(d));
            rise();
        }
        template <class A, class B, class C, class D, class E>
        void emplace(A&& a, B&& b, C&& c, D&& d, E&& e) {
            c_.emplace_back(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c), std::forward<D>(d),
                            std::forward<E>(e));
            rise();
        }
        template <class A, class B, class C, class D, class E, class F>
        void emplace(A&& a, B&& b, C&& c, D&& d, E&& e, F&& f) {
            c_.emplace_back(std::forward<A>(a), std::forward<B>(b), std::forward<C>(c), std::forward<D>(d),
                            std::forward<E>(e), std::forward<F>(f));
            rise();
        }
        void pop() {
            __cppi_check_index(0, c_.size());
            int last = c_.size() - 1;
            swap(c_[0], c_[last]);
            c_.pop_back();
            int i = 0;
            while (true) {
                int largest = i;
                int left = 2 * i + 1;
                int right = left + 1;
                if (left < last && comp_(c_[largest], c_[left])) {
                    largest = left;
                }
                if (right < last && comp_(c_[largest], c_[right])) {
                    largest = right;
                }
                if (largest == i) {
                    break;
                }
                swap(c_[i], c_[largest]);
                i = largest;
            }
        }

    private:
        // The last element goes up to its place in the heap.
        void rise() {
            int i = c_.size() - 1;
            while (i > 0 && comp_(c_[(i - 1) / 2], c_[i])) {
                swap(c_[(i - 1) / 2], c_[i]);
                i = (i - 1) / 2;
            }
        }

        Container c_;
        Compare comp_;
    };
}
)cppi";

}  // namespace

LibraryPart LibraryParts::sequences() noexcept {
    return {LibraryPart::Topic::Sequences, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
