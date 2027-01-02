/// @file Unordered.cpp
/// @brief The part of the library about std::hash and the containers that use it: std::unordered_map....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "hash",
    "unordered_map",
    "unordered_multimap",
    "unordered_multiset",
    "unordered_set",
});

constexpr auto kUses = std::to_array<LibraryPart::Topic>({LibraryPart::Topic::Containers});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::hash ------------------------------------------------------------------------------
    // A number for each value: the same one for equal values. They are those of the library of g++, and so
    // are the numbers of buckets below: the elements of a container come out in the same order as there.

    size_t __hash_text(const char* text, int length) {
        const unsigned long mix = 14313749767032793493UL;
        unsigned long hash = 3339675911UL ^ (static_cast<unsigned long>(length) * mix);
        for (int i = 0; i < length; i += 8) {
            unsigned long eight = 0;
            for (int k = i + 8 < length ? i + 8 : length; k > i; --k) {
                eight = eight << 8 | static_cast<unsigned char>(text[k - 1]);
            }
            if (i + 8 <= length) {
                eight *= mix;
                eight = (eight ^ eight >> 47) * mix;
            }
            hash = (hash ^ eight) * mix;
        }
        hash = (hash ^ hash >> 47) * mix;
        return hash ^ hash >> 47;
    }

    template <class T>
    struct hash;
    template <class T>
        requires(__cppi_is_integral<T>() || __cppi_is_enum<T>())
    struct hash<T> {
        size_t operator()(T value) const { return static_cast<size_t>(value); }
    };
    template <__text_like T>
    struct hash<T> {
        typedef void __takes_long;
        size_t operator()(const T& text) const { return __hash_text(text.data(), text.size()); }
    };
    template <class T>
        requires(__cppi_is_pointer<T>())
    struct hash<T> {
        size_t operator()(T object) const { return __cppi_address(object); }
    };
    template <class T>
        requires(__cppi_is_floating_point<T>())
    struct hash<T> {
        size_t operator()(T value) const {
            char text[400];
            return value == 0 ? 0 : __hash_text(text, __cppi_format_double(text, value, -1, 'g'));
        }
    };

    // --- Unordered containers: std::unordered_set, std::unordered_map and the ones that take a key more than once --

    // At least `n` buckets.
    int __buckets(int n) {
        const int numbers[] = {
            2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83, 89, 97, 103,
            109, 113, 127, 137, 139, 149, 157, 167, 179, 193, 199, 211, 227, 241, 257, 277, 293, 313, 337, 359, 383,
            409, 439, 467, 503, 541, 577, 619, 661, 709, 761, 823, 887, 953, 1031, 1109, 1193, 1289, 1381, 1493,
            1613, 1741, 1879, 2029, 2179, 2357, 2549, 2753, 2971, 3209, 3469, 3739, 4027, 4349, 4703, 5087, 5503,
            5953, 6427, 6949, 7517, 8123, 8783, 9497, 10273, 11113, 12011, 12983, 14033, 15173, 16411, 17749, 19183,
            20753, 22447, 24281, 26267, 28411, 30727, 33223, 35933, 38873, 42043, 45481, 49201, 53201, 57557, 62233,
            67307, 72817, 78779, 85229, 92203, 99733, 107897, 116731, 126271, 136607, 147793, 159871, 172933,
            187091, 202409, 218971, 236897, 256279, 277261, 299951, 324503, 351061, 379787, 410857
        };
        for (int number : numbers) {
            if (number >= n) {
                return number;
            }
        }
        return n | 1;
    }

    template <class T>
    struct __hash_node : __node<T> {
        size_t code;  // the hash of its key

        template <class... Args>
        __hash_node(Args&&... args) : __node<T>(forward<Args>(args)...), code(0) {}
    };

    // The elements are in buckets, by the hash of their key: those of a bucket are together in the ring.
    // `KeyOf` takes the key out of an element.
    template <class T, class K, class KeyOf, class Hash, class Same, bool Many>
    class __table : public __nodes<T> {
        typedef __nodes<T> Base;
        typedef __hash_node<typename Base::value_type> Node;

    public:
        typedef K key_type;
        typedef Hash hasher;
        typedef Same key_equal;
        typedef typename Base::value_type value_type;
        typedef typename Base::iterator iterator;
        typedef typename Base::const_iterator const_iterator;

        __table(int n, const Hash& hash, const Same& same) : hash_(hash), same_(same), firsts_(1, 0), room_(0), load_(1) {
            if (n > 0) {
                rehash(n);
            }
        }
        __table(const __table& other)
            : hash_(other.hash_), same_(other.same_), firsts_(1, 0), room_(0), load_(other.load_) {
            copy(other);
        }
        __table(__table&& other) : hash_(other.hash_), same_(other.same_), firsts_(1, 0), room_(0), load_(other.load_) {
            steal(other);
        }
        ~__table() { clear(); }
        __table& operator=(const __table& other) {
            if (this != &other) {
                clear();
                hash_ = other.hash_;
                same_ = other.same_;
                load_ = other.load_;
                copy(other);
            }
            return *this;
        }
        __table& operator=(__table&& other) {
            if (this != &other) {
                clear();
                hash_ = other.hash_;
                same_ = other.same_;
                steal(other);
            }
            return *this;
        }

        void clear() {
            for (__link* i = ring_.ends.next; i != &ring_.ends;) {
                __link* next = i->next;
                delete static_cast<Node*>(i);
                i = next;
            }
            ring_.reset();
            firsts_.assign(firsts_.size(), 0);
        }

        // One that is there already stays as it was, unless the container takes a key more than once.
        auto insert(const value_type& value) { return put(KeyOf::of(value), value); }
        auto insert(value_type&& value) { return put(KeyOf::of(value), move(value)); }
        iterator insert(const_iterator, const value_type& value) { return where(insert(value)); }
        iterator insert(const_iterator, value_type&& value) { return where(insert(move(value))); }
        void insert(initializer_list<value_type> list) { insert(list.begin(), list.end()); }
        template <class It>
            requires __iterates<It>
        void insert(It first, It last) {
            if constexpr (Many) {
                grow(__steps(first, last));
            }
            for (; first != last; ++first) {
                insert(*first);
            }
        }
        template <class... Args>
        auto emplace(Args&&... args) {
            Node* node = new Node(forward<Args>(args)...);
            node->code = hash_(KeyOf::of(node->value));
            Node* same = find_node(KeyOf::of(node->value), node->code);
            if (!Many && same != 0) {
                delete node;
                return added(same, false);
            }
            return added(add(node, same), true);
        }
        template <class... Args>
        iterator emplace_hint(const_iterator, Args&&... args) {
            return where(emplace(forward<Args>(args)...));
        }
        // Takes the nodes of `other` whose key is not here.
        void merge(__table& other) {
            for (__link* i = other.ring_.ends.next; i != &other.ring_.ends;) {
                Node* node = static_cast<Node*>(i);
                i = i->next;
                Node* same = find_node(KeyOf::of(node->value), node->code);
                if (Many || same == 0) {
                    other.cut(node);
                    add(node, same);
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
            pair<const_iterator, const_iterator> range = equals(key);
            erase(range.first, range.second);
            return before - ring_.size;
        }

        iterator find(const K& key) { return iterator(found(key)); }
        const_iterator find(const K& key) const { return const_iterator(found(key)); }
        bool contains(const K& key) const { return found(key) != &ring_.ends; }
        int count(const K& key) const {
            pair<const_iterator, const_iterator> range = equals(key);
            return __steps(range.first, range.second);
        }
        pair<iterator, iterator> equal_range(const K& key) {
            pair<const_iterator, const_iterator> range = equals(key);
            return pair<iterator, iterator>(iterator(range.first.__at), iterator(range.second.__at));
        }
        pair<const_iterator, const_iterator> equal_range(const K& key) const { return equals(key); }

        Hash hash_function() const { return hash_; }
        Same key_eq() const { return same_; }
        int bucket_count() const { return firsts_.size(); }
        int bucket(const K& key) const { return bucket_of(hash_(key)); }
        int bucket_size(int bucket) const {
            int n = 0;
            for (__link* i = firsts_[bucket]; i != 0; i = next_in(bucket, i)) {
                ++n;
            }
            return n;
        }
        float load_factor() const { return static_cast<float>(ring_.size) / firsts_.size(); }
        float max_load_factor() const { return load_; }
        void max_load_factor(float load) {
            load_ = load;
            room_ = static_cast<int>(firsts_.size() * load_);
        }
        void rehash(int n) {
            int least = __whole(ring_.size + 1);
            n = __buckets(n < least ? least : n);
            if (n != firsts_.size()) {
                spread(n);
            }
        }
        void reserve(int n) { rehash(__whole(n)); }

        bool __equals_to(const __table& other) const {
            if (ring_.size != other.ring_.size) {
                return false;
            }
            for (const auto& value : *this) {
                int here = 0;
                int there = 0;
                pair<const_iterator, const_iterator> range = equals(KeyOf::of(value));
                for (const_iterator i = range.first; i != range.second; ++i) {
                    here += *i == value ? 1 : 0;
                }
                range = other.equals(KeyOf::of(value));
                for (const_iterator i = range.first; i != range.second; ++i) {
                    there += *i == value ? 1 : 0;
                }
                if (here != there) {
                    return false;
                }
            }
            return true;
        }

    protected:
        using Base::ring_;

        // A new element with `key`, made of `args`. Or the one that has it already.
        template <class... Args>
        auto put(const K& key, Args&&... args) {
            size_t code = hash_(key);
            Node* same = find_node(key, code);
            if (!Many && same != 0) {
                return added(same, false);
            }
            Node* node = new Node(forward<Args>(args)...);
            node->code = code;
            return added(add(node, same), true);
        }

    private:
        int bucket_of(size_t code) const { return static_cast<int>(code % firsts_.size()); }
        // The one after `i` in its bucket, or null.
        __link* next_in(int bucket, __link* i) const {
            i = i->next;
            return i->rank >= 0 && bucket_of(static_cast<Node*>(i)->code) == bucket ? i : 0;
        }
        // The first one that has `key`, or null.
        Node* find_node(const K& key, size_t code) const {
            int bucket = bucket_of(code);
            for (__link* i = firsts_[bucket]; i != 0; i = next_in(bucket, i)) {
                Node* node = static_cast<Node*>(i);
                if (node->code == code && same_(key, KeyOf::of(node->value))) {
                    return node;
                }
            }
            return 0;
        }
        __link* found(const K& key) const {
            Node* node = ring_.size == 0 ? 0 : find_node(key, hash_(key));
            return node == 0 ? const_cast<__link*>(&ring_.ends) : node;
        }
        pair<const_iterator, const_iterator> equals(const K& key) const {
            __link* first = found(key);
            __link* last = first;
            while (last->rank >= 0 && same_(key, KeyOf::of(static_cast<Node*>(last)->value))) {
                last = last->next;
            }
            return pair<const_iterator, const_iterator>(const_iterator(first), const_iterator(last));
        }
        auto added(Node* node, bool is_new) {
            if constexpr (Many) {
                return iterator(node);
            } else {
                return pair<iterator, bool>(iterator(node), is_new);
            }
        }
        iterator where(iterator at) { return at; }
        iterator where(const pair<iterator, bool>& at) { return at.first; }

        // `same` is the first one that has its key, if there is one.
        Node* add(Node* node, Node* same) {
            node->rank = 0;
            // The library of g++ looks at all the elements when they are few and their hash takes long: then it goes after.
            const bool after = same != 0 && requires { typename Hash::__takes_long; } && ring_.size <= 20;
            grow(1);
            if (after) {
                ring_.put(node, same->next);
            } else {
                hang(node, same);
            }
            return node;
        }
        // A new one goes before the others of its bucket, and a bucket that had none, before the others.
        void hang(Node* node, __link* before) {
            __link*& first = firsts_[bucket_of(node->code)];
            if (before == 0) {
                before = first == 0 ? ring_.ends.next : first;
            }
            ring_.put(node, before);
            if (first == 0 || first == before) {
                first = node;
            }
        }
        __link* cut(Node* node) {
            int bucket = bucket_of(node->code);
            if (firsts_[bucket] == node) {
                firsts_[bucket] = next_in(bucket, node);
            }
            return ring_.take(node);
        }
        // How many buckets `n` elements need.
        int __whole(int n) const {
            int whole = static_cast<int>(n / load_);
            return whole * load_ < n ? whole + 1 : whole;
        }
        void grow(int more) {
            int n = ring_.size + more;
            if (n > room_) {
                int least = static_cast<int>((room_ == 0 && n < 11 ? 11 : n) / load_);
                if (least >= firsts_.size()) {
                    spread(__buckets(least + 1 < firsts_.size() * 2 ? firsts_.size() * 2 : least + 1));
                } else {
                    max_load_factor(load_);
                }
            }
        }
        void spread(int buckets) {
            __ring all;
            all.steal(ring_);
            firsts_.assign(buckets, 0);
            Node* last = 0;
            while (all.size != 0) {
                Node* node = static_cast<Node*>(all.ends.next);
                all.take(node);
                bool together = Many && last != 0 && bucket_of(last->code) == bucket_of(node->code);
                hang(node, together ? last->next : 0);
                last = node;
            }
            max_load_factor(load_);
        }
        void copy(const __table& other) {
            firsts_.assign(other.firsts_.size(), 0);
            room_ = other.room_;
            for (__link* i = other.ring_.ends.next; i != &other.ring_.ends; i = i->next) {
                Node* node = new Node(static_cast<Node*>(i)->value);
                node->code = static_cast<Node*>(i)->code;
                node->rank = 0;
                ring_.put(node, &ring_.ends);
                __link*& first = firsts_[bucket_of(node->code)];
                first = first == 0 ? node : first;
            }
        }
        void steal(__table& other) {
            ring_.steal(other.ring_);
            firsts_.swap(other.firsts_);
            std::swap(room_, other.room_);
            std::swap(load_, other.load_);
        }

        Hash hash_;
        Same same_;
        vector<__link*> firsts_;  // of each bucket, or null
        int room_;                // how many elements these buckets are for
        float load_;
    };
    template <class T, class K, class KeyOf, class Hash, class Same, bool Many>
    bool operator==(const __table<T, K, KeyOf, Hash, Same, Many>& a, const __table<T, K, KeyOf, Hash, Same, Many>& b) {
        return a.__equals_to(b);
    }
    template <class T, class K, class KeyOf, class Hash, class Same, bool Many>
    bool operator!=(const __table<T, K, KeyOf, Hash, Same, Many>& a, const __table<T, K, KeyOf, Hash, Same, Many>& b) {
        return !a.__equals_to(b);
    }

    template <class T, class Hash = hash<T>, class Same = equal_to<T>>
    class unordered_set : public __table<const T, T, __itself, Hash, Same, false> {
        typedef __table<const T, T, __itself, Hash, Same, false> Table;

    public:
        unordered_set() : Table(0, Hash(), Same()) {}
        explicit unordered_set(int n, const Hash& hash = Hash(), const Same& same = Same()) : Table(n, hash, same) {}
        unordered_set(initializer_list<T> list, int n = 0, const Hash& hash = Hash(), const Same& same = Same())
            : Table(n, hash, same) {
            this->insert(list.begin(), list.end());
        }
        template <class It>
            requires __iterates<It>
        unordered_set(It first, It last, int n = 0, const Hash& hash = Hash(), const Same& same = Same())
            : Table(n, hash, same) {
            this->insert(first, last);
        }
        unordered_set& operator=(initializer_list<T> list) {
            this->clear();
            this->insert(list.begin(), list.end());
            return *this;
        }
        void swap(unordered_set& other) { std::swap(*this, other); }
    };
    template <class T, class Hash = hash<T>, class Same = equal_to<T>>
    class unordered_multiset : public __table<const T, T, __itself, Hash, Same, true> {
        typedef __table<const T, T, __itself, Hash, Same, true> Table;

    public:
        unordered_multiset() : Table(0, Hash(), Same()) {}
        explicit unordered_multiset(int n, const Hash& hash = Hash(), const Same& same = Same()) : Table(n, hash, same) {}
        unordered_multiset(initializer_list<T> list, int n = 0, const Hash& hash = Hash(), const Same& same = Same())
            : Table(max(n, list.size()), hash, same) {
            this->insert(list.begin(), list.end());
        }
        template <class It>
            requires __iterates<It>
        unordered_multiset(It first, It last, int n = 0, const Hash& hash = Hash(), const Same& same = Same())
            : Table(max(n, __steps(first, last)), hash, same) {
            this->insert(first, last);
        }
        unordered_multiset& operator=(initializer_list<T> list) {
            this->clear();
            this->insert(list.begin(), list.end());
            return *this;
        }
        void swap(unordered_multiset& other) { std::swap(*this, other); }
    };

    template <class K, class V, class Hash = hash<K>, class Same = equal_to<K>>
    class unordered_map : public __table<pair<const K, V>, K, __first, Hash, Same, false> {
        typedef __table<pair<const K, V>, K, __first, Hash, Same, false> Table;

    public:
        typedef V mapped_type;
        typedef typename Table::iterator iterator;
        typedef typename Table::value_type value_type;

        unordered_map() : Table(0, Hash(), Same()) {}
        explicit unordered_map(int n, const Hash& hash = Hash(), const Same& same = Same()) : Table(n, hash, same) {}
        unordered_map(initializer_list<value_type> list, int n = 0, const Hash& hash = Hash(), const Same& same = Same())
            : Table(n, hash, same) {
            this->insert(list.begin(), list.end());
        }
        template <class It>
            requires __iterates<It>
        unordered_map(It first, It last, int n = 0, const Hash& hash = Hash(), const Same& same = Same())
            : Table(n, hash, same) {
            this->insert(first, last);
        }
        unordered_map& operator=(initializer_list<value_type> list) {
            this->clear();
            this->insert(list.begin(), list.end());
            return *this;
        }
        void swap(unordered_map& other) { std::swap(*this, other); }

        V& operator[](const K& key) { return try_emplace(key).first->second; }
        V& operator[](K&& key) { return try_emplace(move(key)).first->second; }
        V& at(const K& key) { return __mapped(this->find(key), this->end()); }
        const V& at(const K& key) const { return __mapped(this->find(key), this->end()); }

        template <class... Args>
        pair<iterator, bool> try_emplace(const K& key, Args&&... args) {
            return this->put(key, __from_key(), key, forward<Args>(args)...);
        }
        template <class... Args>
        pair<iterator, bool> try_emplace(K&& key, Args&&... args) {
            return this->put(key, __from_key(), move(key), forward<Args>(args)...);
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
    template <class K, class V, class Hash = hash<K>, class Same = equal_to<K>>
    class unordered_multimap : public __table<pair<const K, V>, K, __first, Hash, Same, true> {
        typedef __table<pair<const K, V>, K, __first, Hash, Same, true> Table;

    public:
        typedef V mapped_type;
        typedef typename Table::value_type value_type;

        unordered_multimap() : Table(0, Hash(), Same()) {}
        explicit unordered_multimap(int n, const Hash& hash = Hash(), const Same& same = Same()) : Table(n, hash, same) {}
        unordered_multimap(initializer_list<value_type> list, int n = 0, const Hash& hash = Hash(),
                           const Same& same = Same())
            : Table(max(n, list.size()), hash, same) {
            this->insert(list.begin(), list.end());
        }
        template <class It>
            requires __iterates<It>
        unordered_multimap(It first, It last, int n = 0, const Hash& hash = Hash(), const Same& same = Same())
            : Table(max(n, __steps(first, last)), hash, same) {
            this->insert(first, last);
        }
        unordered_multimap& operator=(initializer_list<value_type> list) {
            this->clear();
            this->insert(list.begin(), list.end());
            return *this;
        }
        void swap(unordered_multimap& other) { std::swap(*this, other); }
    };
    template <class It>
        requires __iterates<It>
    unordered_set(It, It) -> unordered_set<__element<It>>;
    template <class K, class V>
    unordered_map(initializer_list<pair<K, V>>) -> unordered_map<K, V>;
}
)cppi";

}  // namespace

LibraryPart LibraryParts::unordered() noexcept {
    return {LibraryPart::Topic::Unordered, kSource, kNames, nullptr, kUses};
}

}  // namespace cppi::library
