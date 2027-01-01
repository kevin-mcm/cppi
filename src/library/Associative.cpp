/// @file Associative.cpp
/// @brief The part of the library about containers with keys: std::map....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "map",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::map (a sorted vector of pairs) -------------------------------------------

    template <class K, class V>
    class map {
    public:
        typedef K key_type;
        typedef V mapped_type;
        typedef pair<K, V> value_type;
        typedef pair<K, V>* iterator;
        typedef const pair<K, V>* const_iterator;
        typedef int size_type;

        map() {}
        // A key that appears twice keeps its first value, as in std::map.
        map(initializer_list<pair<K, V>> list) {
            for (const pair<K, V>* p = list.begin(); p != list.end(); ++p) {
                int i = lower_bound(p->first);
                if (i == items_.size() || p->first < items_[i].first) {
                    items_.insert(items_.begin() + i, *p);
                }
            }
        }
        int size() const { return items_.size(); }
        bool empty() const { return items_.empty(); }
        void clear() { items_.clear(); }

        V& operator[](const K& key) {
            int i = lower_bound(key);
            if (i == items_.size() || key < items_[i].first) {
                items_.insert(items_.begin() + i, pair<K, V>(key, V()));
            }
            return items_[i].second;
        }
        V& at(const K& key) {
            int i = lower_bound(key);
            __cppi_check_index(i < items_.size() && !(key < items_[i].first) ? 0 : -1, 1);
            return items_[i].second;
        }
        int count(const K& key) const {
            int i = lower_bound(key);
            return i < items_.size() && !(key < items_[i].first) ? 1 : 0;
        }
        pair<K, V>* find(const K& key) {
            int i = lower_bound(key);
            if (i < items_.size() && !(key < items_[i].first)) {
                return items_.begin() + i;
            }
            return items_.end();
        }
        const pair<K, V>* find(const K& key) const {
            int i = lower_bound(key);
            return count(key) != 0 ? items_.begin() + i : items_.end();
        }
        int erase(const K& key) {
            int i = lower_bound(key);
            if (i < items_.size() && !(key < items_[i].first)) {
                items_.erase(items_.begin() + i);
                return 1;
            }
            return 0;
        }
        pair<K, V>* begin() { return items_.begin(); }
        pair<K, V>* end() { return items_.end(); }
        const pair<K, V>* begin() const { return items_.begin(); }
        const pair<K, V>* end() const { return items_.end(); }

    private:
        int lower_bound(const K& key) const {
            int low = 0;
            int high = items_.size();
            while (low < high) {
                int middle = (low + high) / 2;
                if (items_[middle].first < key) {
                    low = middle + 1;
                } else {
                    high = middle;
                }
            }
            return low;
        }
        vector<pair<K, V>> items_;
    };
}
)cppi";

}  // namespace

LibraryPart LibraryParts::associative() noexcept {
    return {LibraryPart::Topic::Associative, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
