/// @file Containers.cpp
/// @brief The part of the library about what the containers made of nodes share.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr std::array<std::string_view, 0> kNames{};

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- Nodes ----------------------------------------------------------------------------------
    // std::list, std::set, std::map... keep each element in a node of its own, joined to the one before
    // and the one after in a ring. An iterator is a pointer to a node: it stays valid, and the element in
    // its place, until that element is taken out. The ring begins and ends in a link without element.

    struct __link {
        __link* next;
        __link* prev;
        int rank;  // less than 0 in the one without element
    };
    template <class T>
    struct __node : __link {
        T value;

        template <class... Args>
        __node(Args&&... args) : value(forward<Args>(args)...) {}
    };
    struct __ring {
        __link ends;
        int size;

        __ring() { reset(); }
        void reset() {
            ends.next = &ends;
            ends.prev = &ends;
            ends.rank = -1;
            size = 0;
        }
        void put(__link* node, __link* before) {
            node->next = before;
            node->prev = before->prev;
            before->prev->next = node;
            before->prev = node;
            ++size;
        }
        __link* take(__link* node) {
            node->prev->next = node->next;
            node->next->prev = node->prev;
            --size;
            return node->next;
        }
        // Everything `other` has. This one is empty.
        void steal(__ring& other) {
            if (other.size != 0) {
                ends.next = other.ends.next;
                ends.prev = other.ends.prev;
                ends.next->prev = &ends;
                ends.prev->next = &ends;
                size = other.size;
                other.reset();
            }
        }
    };
    // `at`, which has an element. At the end of a container there is none: E0512.
    __link* __with_element(__link* at) {
        return at->rank < 0 ? *__cppi_allocate<__link*>(0) : at;
    }

    template <class T>
    class __node_iterator {
    public:
        typedef decltype(__plain_value(declval<const T&>())) value_type;
        typedef T& reference;
        typedef T* pointer;
        typedef ptrdiff_t difference_type;

        __node_iterator() : __at(0) {}
        explicit __node_iterator(__link* at) : __at(at) {}
        // An `iterator` is a `const_iterator` too.
        template <class U>
            requires(!same_as<U, T> && same_as<const U, T>)
        __node_iterator(const __node_iterator<U>& other) : __at(other.__at) {}

        T& operator*() const { return static_cast<__node<value_type>*>(__with_element(__at))->value; }
        T* operator->() const { return &**this; }
        __node_iterator& operator++() {
            __at = __with_element(__at)->next;
            return *this;
        }
        __node_iterator operator++(int) {
            __node_iterator before = *this;
            ++*this;
            return before;
        }
        __node_iterator& operator--() {
            __at = __at->prev;
            return *this;
        }
        __node_iterator operator--(int) {
            __node_iterator before = *this;
            --*this;
            return before;
        }

        __link* __at;
    };
    template <class T, class U>
    bool operator==(const __node_iterator<T>& a, const __node_iterator<U>& b) { return a.__at == b.__at; }
    template <class T, class U>
    bool operator!=(const __node_iterator<T>& a, const __node_iterator<U>& b) { return a.__at != b.__at; }

    // The iterators of a container of nodes that give a `T`, which is const in the ones that cannot change it.
    template <class T>
    class __nodes {
    public:
        typedef __node_iterator<T> iterator;
        typedef __node_iterator<const T> const_iterator;
        typedef std::reverse_iterator<iterator> reverse_iterator;
        typedef std::reverse_iterator<const_iterator> const_reverse_iterator;
        typedef decltype(__plain_value(declval<const T&>())) value_type;
        typedef T& reference;
        typedef const T& const_reference;
        typedef int size_type;
        typedef ptrdiff_t difference_type;

        bool empty() const { return ring_.size == 0; }
        int size() const { return ring_.size; }

        iterator begin() { return iterator(ring_.ends.next); }
        iterator end() { return iterator(&ring_.ends); }
        const_iterator begin() const { return const_iterator(ring_.ends.next); }
        const_iterator end() const { return const_iterator(const_cast<__link*>(&ring_.ends)); }
        const_iterator cbegin() const { return begin(); }
        const_iterator cend() const { return end(); }
        reverse_iterator rbegin() { return reverse_iterator(end()); }
        reverse_iterator rend() { return reverse_iterator(begin()); }
        const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }
        const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }
        const_reverse_iterator crbegin() const { return rbegin(); }
        const_reverse_iterator crend() const { return rend(); }

    protected:
        __ring ring_;
    };

    // How to take the key out of an element, for the ones that have keys.
    struct __itself {
        template <class T>
        static const T& of(const T& value) {
            return value;
        }
    };
    struct __first {
        template <class P>
        static const typename P::first_type& of(const P& p) {
            return p.first;
        }
    };
    // The value of the element `at` of a map, which must have one.
    template <class It>
    auto& __mapped(It at, It end) {
        if (at == end) {
            throw out_of_range("at: the map does not have this key");
        }
        return at->second;
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::containers() noexcept {
    return {LibraryPart::Topic::Containers, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
