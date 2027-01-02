/// @file Associative.cpp
/// @brief The part of the library about containers in order: std::set, std::map....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "map",
    "multimap",
    "multiset",
    "set",
});

constexpr auto kUses = std::to_array<LibraryPart::Topic>({LibraryPart::Topic::Containers});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- Containers in order: std::set, std::map and the ones that take a key more than once ------------------------

    template <class T>
    struct __tree_node : __node<T> {
        __tree_node* up;
        __tree_node* left;
        __tree_node* right;

        template <class... Args>
        __tree_node(Args&&... args) : __node<T>(forward<Args>(args)...), up(0), left(0), right(0) {}
    };

    template <class U, class K, class Less>
    concept __other_key = !same_as<U, K> && requires { typename Less::is_transparent; };

    // A tree where each node goes after those on its left and before those on its right, and has no more rank
    // than the one above it. Ranks are given at random: whatever the order in which the elements come, it is
    // about as deep as if it were balanced (a treap). `KeyOf` takes the key out of an element.
    template <class T, class K, class KeyOf, class Less, bool Many>
    class __tree : public __nodes<T> {
        typedef __nodes<T> Base;

    public:
        typedef void __container;
        typedef K key_type;
        typedef Less key_compare;
        typedef typename Base::value_type value_type;
        typedef typename Base::iterator iterator;
        typedef typename Base::const_iterator const_iterator;

        __tree() : less_(), root_(0), seed_(1) {}
        explicit __tree(const Less& less) : less_(less), root_(0), seed_(1) {}
        __tree(const __tree& other) : less_(other.less_), root_(0), seed_(1) { add_last(other); }
        __tree(__tree&& other) : less_(other.less_), root_(0), seed_(1) { steal(other); }
        ~__tree() { clear(); }
        __tree& operator=(const __tree& other) {
            if (this != &other) {
                clear();
                less_ = other.less_;
                add_last(other);
            }
            return *this;
        }
        __tree& operator=(__tree&& other) {
            if (this != &other) {
                clear();
                less_ = other.less_;
                steal(other);
            }
            return *this;
        }
        Less key_comp() const { return less_; }

        void clear() {
            for (__link* i = ring_.ends.next; i != &ring_.ends;) {
                __link* next = i->next;
                delete static_cast<Node*>(i);
                i = next;
            }
            ring_.reset();
            root_ = 0;
        }

        // One that is there already stays as it was, unless the container takes a key more than once.
        auto insert(const value_type& value) {
            Place at = place(KeyOf::of(value));
            return added(at.same != 0 ? at.same : hang(new Node(value), at), at.same == 0);
        }
        auto insert(value_type&& value) {
            Place at = place(KeyOf::of(value));
            return added(at.same != 0 ? at.same : hang(new Node(move(value)), at), at.same == 0);
        }
        iterator insert(const_iterator, const value_type& value) { return where(insert(value)); }
        iterator insert(const_iterator, value_type&& value) { return where(insert(move(value))); }
        void insert(initializer_list<value_type> list) { insert(list.begin(), list.end()); }
        template <class It>
            requires __iterates<It>
        void insert(It first, It last) {
            for (; first != last; ++first) {
                insert(*first);
            }
        }
        template <class... Args>
        auto emplace(Args&&... args) {
            Node* node = new Node(forward<Args>(args)...);
            Place at = place(KeyOf::of(node->value));
            if (at.same != 0) {
                delete node;
            }
            return added(at.same != 0 ? at.same : hang(node, at), at.same == 0);
        }
        template <class... Args>
        iterator emplace_hint(const_iterator, Args&&... args) {
            return where(emplace(forward<Args>(args)...));
        }
        // Takes the nodes of `other` whose key is not here.
        void merge(__tree& other) {
            for (__link* i = other.ring_.ends.next; i != &other.ring_.ends;) {
                Node* node = static_cast<Node*>(i);
                i = i->next;
                Place at = place(KeyOf::of(node->value));
                if (at.same == 0) {
                    other.cut(node);
                    hang(node, at);
                }
            }
        }

        iterator erase(const_iterator at) {
            Node* node = static_cast<Node*>(__with_element(at.__at));
            __link* next = cut(node);
            delete node;
            return iterator(next);
        }
        iterator erase(const_iterator first, const_iterator last) {
            while (first != last) {
                first = erase(first);
            }
            return iterator(last.__at);
        }
        int erase(const K& key) {
            int before = ring_.size;
            const_iterator first(first_from(key));
            const_iterator last(first_after(key));
            erase(first, last);
            return before - ring_.size;
        }

        iterator find(const K& key) { return iterator(found(key)); }
        const_iterator find(const K& key) const { return const_iterator(found(key)); }
        bool contains(const K& key) const { return found(key) != &ring_.ends; }
        int count(const K& key) const { return Many ? __steps(lower_bound(key), upper_bound(key)) : contains(key) ? 1 : 0; }
        iterator lower_bound(const K& key) { return iterator(first_from(key)); }
        const_iterator lower_bound(const K& key) const { return const_iterator(first_from(key)); }
        iterator upper_bound(const K& key) { return iterator(first_after(key)); }
        const_iterator upper_bound(const K& key) const { return const_iterator(first_after(key)); }
        pair<iterator, iterator> equal_range(const K& key) {
            return pair<iterator, iterator>(lower_bound(key), upper_bound(key));
        }
        pair<const_iterator, const_iterator> equal_range(const K& key) const {
            return pair<const_iterator, const_iterator>(lower_bound(key), upper_bound(key));
        }
        // With std::less<>, a key is looked for with anything that it can be compared with.
        template <__other_key<K, Less> U>
        iterator find(const U& key) {
            return iterator(found(key));
        }
        template <__other_key<K, Less> U>
        const_iterator find(const U& key) const {
            return const_iterator(found(key));
        }
        template <__other_key<K, Less> U>
        bool contains(const U& key) const {
            return found(key) != &ring_.ends;
        }
        template <__other_key<K, Less> U>
        int count(const U& key) const {
            return __steps(const_iterator(first_from(key)), const_iterator(first_after(key)));
        }
        template <__other_key<K, Less> U>
        iterator lower_bound(const U& key) {
            return iterator(first_from(key));
        }
        template <__other_key<K, Less> U>
        iterator upper_bound(const U& key) {
            return iterator(first_after(key));
        }

    protected:
        typedef __tree_node<value_type> Node;
        // Where a new node goes: on a side of `above`. Or the one that has its key already.
        struct Place {
            Node* above;
            bool left;
            Node* same;
        };

        Place place(const K& key) const {
            Place at = {0, false, 0};
            Node* before = 0;
            for (Node* i = root_; i != 0;) {
                at.above = i;
                at.left = less_(key, KeyOf::of(i->value));
                if (at.left) {
                    i = i->left;
                } else {
                    before = i;
                    i = i->right;
                }
            }
            if (!Many && before != 0 && !less_(KeyOf::of(before->value), key)) {
                at.same = before;
            }
            return at;
        }
        Node* hang(Node* node, const Place& at) {
            Node* above = at.above;
            ring_.put(node, above == 0 ? &ring_.ends : at.left ? above : above->next);
            node->up = above;
            if (above == 0) {
                root_ = node;
            } else if (at.left) {
                above->left = node;
            } else {
                above->right = node;
            }
            seed_ = seed_ * 1103515245 + 12345;
            node->rank = static_cast<int>(seed_ >> 16);
            while (node->up != 0 && node->up->rank < node->rank) {
                lift(node);
            }
            return node;
        }
        // Takes `node` out without destroying it. Gives the one after it.
        __link* cut(Node* node) {
            while (node->left != 0 || node->right != 0) {
                bool left = node->right == 0 || (node->left != 0 && node->left->rank > node->right->rank);
                lift(left ? node->left : node->right);
            }
            if (node->up == 0) {
                root_ = 0;
            } else if (node->up->left == node) {
                node->up->left = 0;
            } else {
                node->up->right = 0;
            }
            return ring_.take(node);
        }
        iterator where(iterator at) { return at; }
        iterator where(const pair<iterator, bool>& at) { return at.first; }

        using Base::ring_;
        Less less_;
        Node* root_;

    private:
        auto added(Node* node, bool is_new) {
            if constexpr (Many) {
                return iterator(node);
            } else {
                return pair<iterator, bool>(iterator(node), is_new);
            }
        }
        // `node` and the one above it change places, which keeps the order.
        void lift(Node* node) {
            Node* above = node->up;
            Node* top = above->up;
            if (above->left == node) {
                above->left = node->right;
                if (node->right != 0) {
                    node->right->up = above;
                }
                node->right = above;
            } else {
                above->right = node->left;
                if (node->left != 0) {
                    node->left->up = above;
                }
                node->left = above;
            }
            above->up = node;
            node->up = top;
            if (top == 0) {
                root_ = node;
            } else if (top->left == above) {
                top->left = node;
            } else {
                top->right = node;
            }
        }
        void add_last(const __tree& other) {
            for (const auto& value : other) {
                hang(new Node(value), Place{ring_.size == 0 ? 0 : static_cast<Node*>(ring_.ends.prev), false, 0});
            }
        }
        void steal(__tree& other) {
            ring_.steal(other.ring_);
            root_ = other.root_;
            other.root_ = 0;
        }

        // The first one that does not go before `key`; the first one that goes after it; the one that has it. Or the end.
        template <class U>
        __link* first_from(const U& key) const {
            __link* out = const_cast<__link*>(&ring_.ends);
            for (Node* i = root_; i != 0;) {
                if (less_(KeyOf::of(i->value), key)) {
                    i = i->right;
                } else {
                    out = i;
                    i = i->left;
                }
            }
            return out;
        }
        template <class U>
        __link* first_after(const U& key) const {
            __link* out = const_cast<__link*>(&ring_.ends);
            for (Node* i = root_; i != 0;) {
                if (less_(key, KeyOf::of(i->value))) {
                    out = i;
                    i = i->left;
                } else {
                    i = i->right;
                }
            }
            return out;
        }
        template <class U>
        __link* found(const U& key) const {
            __link* at = first_from(key);
            bool none = at->rank < 0 || less_(key, KeyOf::of(static_cast<Node*>(at)->value));
            return none ? const_cast<__link*>(&ring_.ends) : at;
        }

        unsigned int seed_;
    };

    template <class T, class Less = less<T>>
    class set : public __tree<const T, T, __itself, Less, false> {
        typedef __tree<const T, T, __itself, Less, false> Tree;

    public:
        set() {}
        explicit set(const Less& less) : Tree(less) {}
        set(initializer_list<T> list, const Less& less = Less()) : Tree(less) { this->insert(list.begin(), list.end()); }
        template <class It>
            requires __iterates<It>
        set(It first, It last, const Less& less = Less()) : Tree(less) {
            this->insert(first, last);
        }
        set& operator=(initializer_list<T> list) { return *this = set(list, this->less_); }
        void swap(set& other) { std::swap(*this, other); }
    };
    template <class T, class Less = less<T>>
    class multiset : public __tree<const T, T, __itself, Less, true> {
        typedef __tree<const T, T, __itself, Less, true> Tree;

    public:
        multiset() {}
        explicit multiset(const Less& less) : Tree(less) {}
        multiset(initializer_list<T> list, const Less& less = Less()) : Tree(less) {
            this->insert(list.begin(), list.end());
        }
        template <class It>
            requires __iterates<It>
        multiset(It first, It last, const Less& less = Less()) : Tree(less) {
            this->insert(first, last);
        }
        multiset& operator=(initializer_list<T> list) { return *this = multiset(list, this->less_); }
        void swap(multiset& other) { std::swap(*this, other); }
    };

    template <class K, class V, class Less = less<K>>
    class map : public __tree<pair<const K, V>, K, __first, Less, false> {
        typedef __tree<pair<const K, V>, K, __first, Less, false> Tree;
        typedef typename Tree::Node Node;
        typedef typename Tree::Place Place;

    public:
        typedef V mapped_type;
        typedef typename Tree::iterator iterator;
        typedef typename Tree::value_type value_type;

        map() {}
        explicit map(const Less& less) : Tree(less) {}
        map(initializer_list<value_type> list, const Less& less = Less()) : Tree(less) {
            this->insert(list.begin(), list.end());
        }
        template <class It>
            requires __iterates<It>
        map(It first, It last, const Less& less = Less()) : Tree(less) {
            this->insert(first, last);
        }
        map& operator=(initializer_list<value_type> list) { return *this = map(list, this->less_); }
        void swap(map& other) { std::swap(*this, other); }

        V& operator[](const K& key) { return try_emplace(key).first->second; }
        V& operator[](K&& key) { return try_emplace(move(key)).first->second; }
        V& at(const K& key) { return __mapped(this->find(key), this->end()); }
        const V& at(const K& key) const { return __mapped(this->find(key), this->end()); }

        template <class... Args>
        pair<iterator, bool> try_emplace(const K& key, Args&&... args) {
            Place at = this->place(key);
            bool is_new = at.same == 0;
            Node* node = is_new ? this->hang(new Node(__from_key(), key, forward<Args>(args)...), at) : at.same;
            return pair<iterator, bool>(iterator(node), is_new);
        }
        template <class... Args>
        pair<iterator, bool> try_emplace(K&& key, Args&&... args) {
            Place at = this->place(key);
            bool is_new = at.same == 0;
            Node* node = is_new ? this->hang(new Node(__from_key(), move(key), forward<Args>(args)...), at) : at.same;
            return pair<iterator, bool>(iterator(node), is_new);
        }
        template <class U>
        pair<iterator, bool> insert_or_assign(const K& key, U&& value) {
            pair<iterator, bool> out = try_emplace(key, forward<U>(value));
            if (!out.second) {
                out.first->second = forward<U>(value);
            }
            return out;
        }
    };
    template <class K, class V, class Less = less<K>>
    class multimap : public __tree<pair<const K, V>, K, __first, Less, true> {
        typedef __tree<pair<const K, V>, K, __first, Less, true> Tree;

    public:
        typedef V mapped_type;
        typedef typename Tree::value_type value_type;

        multimap() {}
        explicit multimap(const Less& less) : Tree(less) {}
        multimap(initializer_list<value_type> list, const Less& less = Less()) : Tree(less) {
            this->insert(list.begin(), list.end());
        }
        template <class It>
            requires __iterates<It>
        multimap(It first, It last, const Less& less = Less()) : Tree(less) {
            this->insert(first, last);
        }
        multimap& operator=(initializer_list<value_type> list) { return *this = multimap(list, this->less_); }
        void swap(multimap& other) { std::swap(*this, other); }
    };
    template <class It>
        requires __iterates<It>
    set(It, It) -> set<__element<It>>;
    template <class K, class V>
    map(initializer_list<pair<K, V>>) -> map<K, V>;
}
)cppi";

}  // namespace

LibraryPart LibraryParts::associative() noexcept {
    return {LibraryPart::Topic::Associative, kSource, kNames, nullptr, kUses};
}

}  // namespace cppi::library
