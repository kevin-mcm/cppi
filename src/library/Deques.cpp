/// @file Deques.cpp
/// @brief The part of the library about std::deque and its adaptors: std::queue, std::stack....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "deque",
    "priority_queue",
    "queue",
    "stack",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::deque -----------------------------------------------------------------------------
    // Its elements are in blocks of one size, and a table says where each block is. To grow at either end moves
    // no element: what refers to one stays valid.

    // The element number `at` of `owner`.
    template <class Owner, class T>
    class __place_iterator {
    public:
        typedef decltype(__plain_value(declval<const T&>())) value_type;
        typedef T& reference;
        typedef T* pointer;
        typedef ptrdiff_t difference_type;

        __place_iterator() : __owner(0), __at(0) {}
        __place_iterator(Owner* owner, int at) : __owner(owner), __at(at) {}
        // An `iterator` is a `const_iterator` too.
        template <class O, class U>
            requires(!same_as<U, T> && same_as<const U, T>)
        __place_iterator(const __place_iterator<O, U>& other) : __owner(other.__owner), __at(other.__at) {}

        T& operator*() const { return (*__owner)[__at]; }
        T* operator->() const { return &(*__owner)[__at]; }
        T& operator[](int n) const { return (*__owner)[__at + n]; }
        __place_iterator& operator++() { return *this += 1; }
        __place_iterator& operator--() { return *this += -1; }
        __place_iterator operator++(int) {
            *this += 1;
            return *this - 1;
        }
        __place_iterator operator--(int) {
            *this += -1;
            return *this + 1;
        }
        __place_iterator& operator+=(int n) {
            __at += n;
            return *this;
        }
        __place_iterator& operator-=(int n) { return *this += -n; }
        __place_iterator operator+(int n) const { return __place_iterator(__owner, __at + n); }
        __place_iterator operator-(int n) const { return __place_iterator(__owner, __at - n); }
        friend __place_iterator operator+(int n, const __place_iterator& at) { return at + n; }

        Owner* __owner;
        int __at;
    };
    template <class O, class T, class P, class U>
    int operator-(const __place_iterator<O, T>& a, const __place_iterator<P, U>& b) { return a.__at - b.__at; }
    template <class O, class T, class P, class U>
    bool operator==(const __place_iterator<O, T>& a, const __place_iterator<P, U>& b) { return a.__at == b.__at; }
    template <class O, class T, class P, class U>
    bool operator!=(const __place_iterator<O, T>& a, const __place_iterator<P, U>& b) { return a.__at != b.__at; }
    template <class O, class T, class P, class U>
    bool operator<(const __place_iterator<O, T>& a, const __place_iterator<P, U>& b) { return a.__at < b.__at; }
    template <class O, class T, class P, class U>
    bool operator>(const __place_iterator<O, T>& a, const __place_iterator<P, U>& b) { return a.__at > b.__at; }
    template <class O, class T, class P, class U>
    bool operator<=(const __place_iterator<O, T>& a, const __place_iterator<P, U>& b) { return a.__at <= b.__at; }
    template <class O, class T, class P, class U>
    bool operator>=(const __place_iterator<O, T>& a, const __place_iterator<P, U>& b) { return a.__at >= b.__at; }

    template <class T>
    class deque {
    public:
        typedef T value_type;
        typedef T& reference;
        typedef const T& const_reference;
        typedef __place_iterator<deque<T>, T> iterator;
        typedef __place_iterator<const deque<T>, const T> const_iterator;
        typedef std::reverse_iterator<iterator> reverse_iterator;
        typedef std::reverse_iterator<const_iterator> const_reverse_iterator;
        typedef int size_type;
        typedef ptrdiff_t difference_type;
        typedef void __container;

        deque() { forget(); }
        explicit deque(int n) {
            forget();
            resize(n);
        }
        deque(int n, const T& value) {
            forget();
            resize(n, value);
        }
        deque(initializer_list<T> list) {
            forget();
            append(list.begin(), list.end());
        }
        template <class It>
            requires __iterates<It>
        deque(It first, It last) {
            forget();
            append(first, last);
        }
        deque(const deque<T>& other) {
            forget();
            append(other.begin(), other.end());
        }
        deque(deque<T>&& other) { steal(other); }
        ~deque() { drop(); }
        deque<T>& operator=(const deque<T>& other) {
            if (this != &other) {
                assign(other.begin(), other.end());
            }
            return *this;
        }
        deque<T>& operator=(deque<T>&& other) {
            if (this != &other) {
                drop();
                steal(other);
            }
            return *this;
        }
        deque<T>& operator=(initializer_list<T> list) {
            assign(list.begin(), list.end());
            return *this;
        }
        void assign(int n, const T& value) {
            T kept = value;
            clear();
            resize(n, kept);
        }
        void assign(initializer_list<T> list) { assign(list.begin(), list.end()); }
        template <class It>
            requires __iterates<It>
        void assign(It first, It last) {
            clear();
            append(first, last);
        }

        int size() const { return size_; }
        bool empty() const { return size_ == 0; }
        T& operator[](int i) {
            __cppi_check_index(i, size_);
            return *slot(i);
        }
        const T& operator[](int i) const {
            __cppi_check_index(i, size_);
            return *slot(i);
        }
        T& at(int i) {
            check(i);
            return *slot(i);
        }
        const T& at(int i) const {
            check(i);
            return *slot(i);
        }
        T& front() { return (*this)[0]; }
        T& back() { return (*this)[size_ - 1]; }
        const T& front() const { return (*this)[0]; }
        const T& back() const { return (*this)[size_ - 1]; }

        iterator begin() { return iterator(this, 0); }
        iterator end() { return iterator(this, size_); }
        const_iterator begin() const { return const_iterator(this, 0); }
        const_iterator end() const { return const_iterator(this, size_); }
        const_iterator cbegin() const { return begin(); }
        const_iterator cend() const { return end(); }
        reverse_iterator rbegin() { return reverse_iterator(end()); }
        reverse_iterator rend() { return reverse_iterator(begin()); }
        const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }
        const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }
        const_reverse_iterator crbegin() const { return rbegin(); }
        const_reverse_iterator crend() const { return rend(); }

        void push_back(const T& value) { emplace_back(value); }
        void push_back(T&& value) { emplace_back(move(value)); }
        void push_front(const T& value) { emplace_front(value); }
        void push_front(T&& value) { emplace_front(move(value)); }
        template <class... Args>
        T& emplace_back(Args&&... args) {
            T* at = room(size_);
            __cppi_construct(at, forward<Args>(args)...);
            ++size_;
            return *at;
        }
        template <class... Args>
        T& emplace_front(Args&&... args) {
            T* at = room(-1);
            __cppi_construct(at, forward<Args>(args)...);
            first_ = (first_ + places() - 1) % places();
            ++size_;
            return *at;
        }
        void pop_back() {
            __cppi_check_index(size_ - 1, size_);
            --size_;
            __cppi_destroy(slot(size_));
        }
        void pop_front() {
            __cppi_check_index(0, size_);
            __cppi_destroy(slot(0));
            first_ = (first_ + 1) % places();
            --size_;
        }
        void clear() {
            while (size_ > 0) {
                pop_back();
            }
        }
        void resize(int n) {
            while (size_ > n) {
                pop_back();
            }
            while (size_ < n) {
                emplace_back();
            }
        }
        void resize(int n, const T& value) {
            while (size_ > n) {
                pop_back();
            }
            while (size_ < n) {
                push_back(value);
            }
        }
        void shrink_to_fit() {}
        void swap(deque<T>& other) {
            std::swap(blocks_, other.blocks_);
            std::swap(table_, other.table_);
            std::swap(first_, other.first_);
            std::swap(size_, other.size_);
        }

        iterator insert(const_iterator at, const T& value) { return emplace(at, value); }
        iterator insert(const_iterator at, T&& value) { return emplace(at, move(value)); }
        iterator insert(const_iterator at, int n, const T& value) {
            int old = size_;
            resize(old + n, value);
            return settle(at.__at, old);
        }
        iterator insert(const_iterator at, initializer_list<T> list) { return insert(at, list.begin(), list.end()); }
        template <class It>
            requires __iterates<It>
        iterator insert(const_iterator at, It first, It last) {
            int old = size_;
            append(first, last);
            return settle(at.__at, old);
        }
        template <class... Args>
        iterator emplace(const_iterator at, Args&&... args) {
            if (at.__at == 0) {
                emplace_front(forward<Args>(args)...);
                return begin();
            }
            emplace_back(forward<Args>(args)...);
            return settle(at.__at, size_ - 1);
        }
        iterator erase(const_iterator at) {
            __cppi_check_index(at.__at, size_);
            return erase(at, at + 1);
        }
        iterator erase(const_iterator first, const_iterator last) {
            int n = last - first;
            if (first.__at == 0) {
                for (int i = 0; i < n; ++i) {
                    pop_front();
                }
            } else if (n > 0) {
                for (int i = last.__at; i < size_; ++i) {
                    *slot(i - n) = move(*slot(i));
                }
                for (int i = 0; i < n; ++i) {
                    pop_back();
                }
            }
            return iterator(this, first.__at);
        }

    private:
        enum { kBlock = 16 };

        int places() const { return table_ * kBlock; }
        T* slot(int i) const {
            int at = (first_ + i) % places();
            return blocks_[at / kBlock] + at % kBlock;
        }
        void check(int i) const {
            if (i < 0 || i >= size_) {
                throw out_of_range("deque::at: index out of range");
            }
        }
        // Where the element `i` goes, which is the one after the last or the one before the first (-1). The table
        // goes round, and a block of it is always free: the first and the last elements are never in the same one.
        T* room(int i) {
            if (size_ + kBlock >= places()) {
                int table = table_ == 0 ? 4 : table_ * 2;
                T** blocks = __cppi_allocate<T*>(table);
                for (int k = 0; k < table; ++k) {
                    __cppi_construct(blocks + k, 0);
                    if (k < table_) {
                        blocks[k] = blocks_[(first_ / kBlock + k) % table_];
                    }
                }
                __cppi_deallocate(blocks_);
                blocks_ = blocks;
                first_ = first_ % kBlock;
                table_ = table;
            }
            int at = (first_ + i + places()) % places();
            if (blocks_[at / kBlock] == 0) {
                blocks_[at / kBlock] = __cppi_allocate<T>(kBlock);
            }
            return blocks_[at / kBlock] + at % kBlock;
        }
        template <class It>
        void append(It first, It last) {
            for (; first != last; ++first) {
                push_back(*first);
            }
        }
        // Takes the elements from `from` to the end, which are new, to the place `at`.
        iterator settle(int at, int from) {
            turn(at, from);
            turn(from, size_);
            turn(at, size_);
            return iterator(this, at);
        }
        void turn(int first, int last) {
            for (--last; first < last; ++first, --last) {
                std::swap(*slot(first), *slot(last));
            }
        }
        void drop() {
            clear();
            for (int k = 0; k < table_; ++k) {
                __cppi_deallocate(blocks_[k]);
            }
            __cppi_deallocate(blocks_);
        }
        void forget() {
            blocks_ = 0;
            table_ = 0;
            first_ = 0;
            size_ = 0;
        }
        void steal(deque<T>& other) {
            blocks_ = other.blocks_;
            table_ = other.table_;
            first_ = other.first_;
            size_ = other.size_;
            other.forget();
        }

        T** blocks_;
        int table_;  // how many blocks it has room for
        int first_;  // the place of the first element
        int size_;
    };
    template <class It>
        requires __iterates<It>
    deque(It, It) -> deque<__element<It>>;

    // --- Adaptors: std::queue, std::stack, std::priority_queue ------------------------------------
    // front, back, top and pop of an empty one are undefined in real C++; here they stop with E0503.

    template <class T, class Container = deque<T>>
    class queue {
    public:
        typedef T value_type;
        typedef T& reference;
        typedef const T& const_reference;
        typedef int size_type;
        typedef Container container_type;
        typedef void __adaptor;

        queue() {}
        explicit queue(const Container& from) : c(from) {}
        explicit queue(Container&& from) : c(move(from)) {}

        bool empty() const { return c.empty(); }
        int size() const { return c.size(); }
        T& front() { return c.front(); }
        const T& front() const { return c.front(); }
        T& back() { return c.back(); }
        const T& back() const { return c.back(); }
        void push(const T& value) { c.push_back(value); }
        void push(T&& value) { c.push_back(move(value)); }
        template <class... Args>
        decltype(auto) emplace(Args&&... args) {
            return c.emplace_back(forward<Args>(args)...);
        }
        void pop() { c.pop_front(); }
        void swap(queue& other) { std::swap(c, other.c); }
        const Container& __held() const { return c; }

    protected:
        Container c;
    };
    template <class T, class Container = deque<T>>
    class stack {
    public:
        typedef T value_type;
        typedef T& reference;
        typedef const T& const_reference;
        typedef int size_type;
        typedef Container container_type;
        typedef void __adaptor;

        stack() {}
        explicit stack(const Container& from) : c(from) {}
        explicit stack(Container&& from) : c(move(from)) {}

        bool empty() const { return c.empty(); }
        int size() const { return c.size(); }
        T& top() { return c.back(); }
        const T& top() const { return c.back(); }
        void push(const T& value) { c.push_back(value); }
        void push(T&& value) { c.push_back(move(value)); }
        template <class... Args>
        decltype(auto) emplace(Args&&... args) {
            return c.emplace_back(forward<Args>(args)...);
        }
        void pop() { c.pop_back(); }
        void swap(stack& other) { std::swap(c, other.c); }
        const Container& __held() const { return c; }

    protected:
        Container c;
    };
    template <class A>
    concept __adapts = requires { typename A::__adaptor; };
    template <__adapts A>
    bool operator==(const A& a, const A& b) { return a.__held() == b.__held(); }
    template <__adapts A>
    bool operator!=(const A& a, const A& b) { return !(a == b); }
    template <__adapts A>
    bool operator<(const A& a, const A& b) { return a.__held() < b.__held(); }

    // A binary heap: with std::less, the largest element is on top.
    template <class T, class Container = vector<T>, class Compare = less<T>>
    class priority_queue {
    public:
        typedef T value_type;
        typedef const T& const_reference;
        typedef int size_type;
        typedef Container container_type;
        typedef Compare value_compare;

        priority_queue() : comp() {}
        explicit priority_queue(const Compare& compare) : comp(compare) {}
        priority_queue(const Compare& compare, const Container& from) : comp(compare) { add(from.begin(), from.end()); }
        template <class It>
            requires __iterates<It>
        priority_queue(It first, It last, const Compare& compare = Compare()) : comp(compare) {
            add(first, last);
        }

        bool empty() const { return c.empty(); }
        int size() const { return c.size(); }
        const T& top() const { return c.front(); }
        void push(const T& value) {
            c.push_back(value);
            rise(c.size() - 1);
        }
        void push(T&& value) {
            c.push_back(move(value));
            rise(c.size() - 1);
        }
        template <class... Args>
        void emplace(Args&&... args) {
            c.emplace_back(forward<Args>(args)...);
            rise(c.size() - 1);
        }
        void pop() {
            const int last = c.size() - 1;
            __cppi_check_index(0, last + 1);
            if (last > 0) {
                T value = move(c[last]);
                // The place of the first one goes down to the bottom, and the last one rises from there: of those
                // with the same priority, the one that other compilers would take comes out first.
                int i = 0;
                for (int child = 2; child <= last; child = 2 * i + 2) {
                    if (child == last || comp(c[child], c[child - 1])) {
                        --child;
                    }
                    c[i] = move(c[child]);
                    i = child;
                }
                c[i] = move(value);
                rise(i);
            }
            c.pop_back();
        }
        void swap(priority_queue& other) { std::swap(*this, other); }

    protected:
        Container c;
        Compare comp;

    private:
        template <class It>
        void add(It first, It last) {
            for (; first != last; ++first) {
                push(*first);
            }
        }
        // The element `i` goes up until the one above is not smaller.
        void rise(int i) {
            while (i > 0 && comp(c[(i - 1) / 2], c[i])) {
                std::swap(c[(i - 1) / 2], c[i]);
                i = (i - 1) / 2;
            }
        }
    };
    template <class Container>
    queue(Container) -> queue<typename Container::value_type, Container>;
    template <class Container>
    stack(Container) -> stack<typename Container::value_type, Container>;
    template <class Compare, class Container>
    priority_queue(Compare, Container) -> priority_queue<typename Container::value_type, Container, Compare>;
    template <class It>
        requires __iterates<It>
    priority_queue(It, It) -> priority_queue<__element<It>>;
}
)cppi";

}  // namespace

LibraryPart LibraryParts::deques() noexcept {
    return {LibraryPart::Topic::Deques, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
