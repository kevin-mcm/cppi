/// @file Lists.cpp
/// @brief The part of the library about std::list.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "list",
});

constexpr auto kUses = std::to_array<LibraryPart::Topic>({LibraryPart::Topic::Containers});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::list ------------------------------------------------------------------------------

    template <class T>
    class list : public __nodes<T> {
        typedef __nodes<T> Base;
        typedef __node<T> Node;

    public:
        typedef typename Base::iterator iterator;
        typedef typename Base::const_iterator const_iterator;
        typedef void __container;

        list() {}
        explicit list(int n) { resize(n); }
        list(int n, const T& value) { insert(begin(), n, value); }
        list(initializer_list<T> list) { insert(begin(), list.begin(), list.end()); }
        template <class It>
            requires __iterates<It>
        list(It first, It last) {
            insert(begin(), first, last);
        }
        list(const list<T>& other) { insert(begin(), other.begin(), other.end()); }
        list(list<T>&& other) { ring_.steal(other.ring_); }
        ~list() { clear(); }

        list<T>& operator=(const list<T>& other) {
            if (this != &other) {
                assign(other.begin(), other.end());
            }
            return *this;
        }
        list<T>& operator=(list<T>&& other) {
            if (this != &other) {
                clear();
                ring_.steal(other.ring_);
            }
            return *this;
        }
        list<T>& operator=(initializer_list<T> list) {
            assign(list.begin(), list.end());
            return *this;
        }
        void assign(int n, const T& value) {
            T kept = value;
            clear();
            insert(begin(), n, kept);
        }
        void assign(initializer_list<T> list) { assign(list.begin(), list.end()); }
        template <class It>
            requires __iterates<It>
        void assign(It first, It last) {
            clear();
            insert(begin(), first, last);
        }

        T& front() { return *begin(); }
        T& back() { return *--end(); }
        const T& front() const { return *begin(); }
        const T& back() const { return *--end(); }

        void clear() {
            for (__link* i = ring_.ends.next; i != &ring_.ends;) {
                __link* next = i->next;
                delete static_cast<Node*>(i);
                i = next;
            }
            ring_.reset();
        }
        void push_back(const T& value) { join(&ring_.ends, new Node(value)); }
        void push_back(T&& value) { join(&ring_.ends, new Node(move(value))); }
        void push_front(const T& value) { join(ring_.ends.next, new Node(value)); }
        void push_front(T&& value) { join(ring_.ends.next, new Node(move(value))); }
        template <class... Args>
        T& emplace_back(Args&&... args) {
            return *join(&ring_.ends, new Node(forward<Args>(args)...));
        }
        template <class... Args>
        T& emplace_front(Args&&... args) {
            return *join(ring_.ends.next, new Node(forward<Args>(args)...));
        }
        void pop_back() { erase(--end()); }
        void pop_front() { erase(begin()); }

        iterator insert(const_iterator at, const T& value) { return join(at.__at, new Node(value)); }
        iterator insert(const_iterator at, T&& value) { return join(at.__at, new Node(move(value))); }
        iterator insert(const_iterator at, int n, const T& value) {
            iterator first(at.__at);
            for (int i = 0; i < n; ++i) {
                iterator added = insert(at, value);
                first = i == 0 ? added : first;
            }
            return first;
        }
        iterator insert(const_iterator at, initializer_list<T> list) { return insert(at, list.begin(), list.end()); }
        template <class It>
            requires __iterates<It>
        iterator insert(const_iterator at, It from, It last) {
            iterator first(at.__at);
            for (bool none = true; from != last; ++from) {
                iterator added = insert(at, *from);
                first = none ? added : first;
                none = false;
            }
            return first;
        }
        template <class... Args>
        iterator emplace(const_iterator at, Args&&... args) {
            return join(at.__at, new Node(forward<Args>(args)...));
        }
        iterator erase(const_iterator at) {
            __link* node = __with_element(at.__at);
            __link* next = ring_.take(node);
            delete static_cast<Node*>(node);
            return iterator(next);
        }
        iterator erase(const_iterator first, const_iterator last) {
            while (first != last) {
                first = erase(first);
            }
            return iterator(last.__at);
        }
        void resize(int n) {
            while (ring_.size > n) {
                pop_back();
            }
            while (ring_.size < n) {
                emplace_back();
            }
        }
        void resize(int n, const T& value) {
            while (ring_.size > n) {
                pop_back();
            }
            while (ring_.size < n) {
                push_back(value);
            }
        }
        void swap(list<T>& other) { std::swap(*this, other); }

        // --- Nodes that change places: nothing is copied, and iterators stay valid ---

        void splice(const_iterator at, list<T>& other) { splice(at, other, other.begin(), other.end()); }
        void splice(const_iterator at, list<T>&& other) { splice(at, other); }
        void splice(const_iterator at, list<T>& other, const_iterator one) {
            if (at != one) {
                const_iterator next = one;
                splice(at, other, one, ++next);
            }
        }
        void splice(const_iterator at, list<T>& other, const_iterator first, const_iterator last) {
            while (first != last) {
                __link* node = first.__at;
                ++first;
                if (node != at.__at) {
                    other.ring_.take(node);
                    ring_.put(node, at.__at);
                }
            }
        }
        void reverse() {
            for (__link* i = ring_.ends.next; i != &ring_.ends; i = i->prev) {
                std::swap(i->next, i->prev);
            }
            std::swap(ring_.ends.next, ring_.ends.prev);
        }
        template <class Less>
        void merge(list<T>& other, Less less) {
            const_iterator at = begin();
            while (this != &other && !other.empty()) {
                while (at != end() && !less(other.front(), *at)) {
                    ++at;
                }
                splice(at, other, other.begin());
            }
        }
        void merge(list<T>& other) { merge(other, std::less<T>()); }
        void merge(list<T>&& other) { merge(other, std::less<T>()); }
        template <class Less>
        void sort(Less less) {
            if (ring_.size > 1) {
                list<T> half;
                half.splice(half.begin(), *this, begin(), __ahead(begin(), ring_.size / 2));
                sort(less);
                half.sort(less);
                half.merge(*this, less);
                ring_.steal(half.ring_);
            }
        }
        void sort() { sort(std::less<T>()); }
        template <class Pred>
        int remove_if(Pred pred) {
            int before = ring_.size;
            for (const_iterator i = begin(); i != end();) {
                if (pred(*i)) {
                    i = erase(i);
                } else {
                    ++i;
                }
            }
            return before - ring_.size;
        }
        int remove(const T& value) {
            T kept = value;  // it may be one of those that go
            return remove_if([&](const T& x) { return x == kept; });
        }
        template <class Same>
        int unique(Same same) {
            int before = ring_.size;
            if (!empty()) {
                for (iterator i = begin(); ++i != end();) {
                    iterator one = i;
                    if (same(*--one, *i)) {
                        erase(i);
                        i = one;
                    }
                }
            }
            return before - ring_.size;
        }
        int unique() {
            return unique([](const T& a, const T& b) { return a == b; });
        }

    private:
        using Base::ring_;

        iterator join(__link* before, Node* node) {
            node->rank = 0;
            ring_.put(node, before);
            return iterator(node);
        }
    };
    template <class It>
        requires __iterates<It>
    list(It, It) -> list<__element<It>>;
}
)cppi";

}  // namespace

LibraryPart LibraryParts::lists() noexcept {
    return {LibraryPart::Topic::Lists, kSource, kNames, nullptr, kUses};
}

}  // namespace cppi::library
