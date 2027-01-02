/// @file Iterators.cpp
/// @brief The part of the library about iterators: std::next, std::begin, std::back_inserter....
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "advance",
    "back_insert_iterator",
    "back_inserter",
    "begin",
    "bidirectional_iterator_tag",
    "cbegin",
    "cend",
    "contiguous_iterator_tag",
    "crbegin",
    "crend",
    "data",
    "distance",
    "empty",
    "end",
    "forward_iterator_tag",
    "front_insert_iterator",
    "front_inserter",
    "input_iterator_tag",
    "insert_iterator",
    "inserter",
    "iter_difference_t",
    "iter_reference_t",
    "iter_value_t",
    "iterator_traits",
    "make_move_iterator",
    "make_reverse_iterator",
    "move_iterator",
    "next",
    "ostream_iterator",
    "output_iterator_tag",
    "prev",
    "random_access_iterator_tag",
    "rbegin",
    "rend",
    "size",
    "ssize",
});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- What an iterator is ---------------------------------------------------------------

    struct input_iterator_tag {};
    struct output_iterator_tag {};
    struct forward_iterator_tag : input_iterator_tag {};
    struct bidirectional_iterator_tag : forward_iterator_tag {};
    struct random_access_iterator_tag : bidirectional_iterator_tag {};
    struct contiguous_iterator_tag : random_access_iterator_tag {};

    // What its class says or, if it says nothing, what can be done with it.
    template <class It>
    auto __category(It it) {
        if constexpr (requires { typename It::iterator_category; }) {
            return typename It::iterator_category();
        } else if constexpr (requires { it - it; }) {
            return random_access_iterator_tag();
        } else if constexpr (requires { --it; }) {
            return bidirectional_iterator_tag();
        } else if constexpr (requires { it == it; }) {
            return forward_iterator_tag();
        } else {
            return output_iterator_tag();
        }
    }
    template <class It>
    struct iterator_traits {
        typedef __element<It> value_type;
        typedef ptrdiff_t difference_type;
        typedef decltype(*declval<It&>()) reference;
        typedef decltype(&*declval<It&>()) pointer;
        typedef decltype(__category(declval<It&>())) iterator_category;
    };
    template <class It>
    using iter_value_t = typename iterator_traits<It>::value_type;
    template <class It>
    using iter_reference_t = typename iterator_traits<It>::reference;
    template <class It>
    using iter_difference_t = typename iterator_traits<It>::difference_type;

    // --- From one to another -----------------------------------------------------------------

    template <class It>
    void advance(It& at, int n) {
        at = __ahead(at, n);
    }
    template <class It>
    It next(It at, int n = 1) {
        return __ahead(at, n);
    }
    template <class It>
    It prev(It at, int n = 1) {
        return __ahead(at, -n);
    }
    template <class It>
    int distance(It first, It last) {
        return __steps(first, last);
    }

    // --- The ends of what can be gone through: a container or an array ------------------------------

    template <class C>
    auto begin(C& c) {
        return c.begin();
    }
    template <class C>
    auto begin(const C& c) {
        return c.begin();
    }
    template <class T, size_t N>
    T* begin(T (&array)[N]) {
        return array;
    }
    template <class C>
    auto end(C& c) {
        return c.end();
    }
    template <class C>
    auto end(const C& c) {
        return c.end();
    }
    template <class T, size_t N>
    T* end(T (&array)[N]) {
        return array + N;
    }
    template <class C>
    auto cbegin(const C& c) {
        return std::begin(c);
    }
    template <class C>
    auto cend(const C& c) {
        return std::end(c);
    }
    template <class It>
    std::reverse_iterator<It> make_reverse_iterator(It at) {
        return std::reverse_iterator<It>(at);
    }
    template <class C>
    auto rbegin(C& c) {
        return make_reverse_iterator(std::end(c));
    }
    template <class C>
    auto rend(C& c) {
        return make_reverse_iterator(std::begin(c));
    }
    template <class C>
    auto crbegin(const C& c) {
        return make_reverse_iterator(std::end(c));
    }
    template <class C>
    auto crend(const C& c) {
        return make_reverse_iterator(std::begin(c));
    }
    template <class C>
    constexpr auto size(const C& c) {
        return c.size();
    }
    template <class T, size_t N>
    constexpr size_t size(const T (&)[N]) {
        return N;
    }
    template <class C>
    constexpr ptrdiff_t ssize(const C& c) {
        return std::size(c);
    }
    template <class C>
    constexpr bool empty(const C& c) {
        return c.empty();
    }
    template <class C>
    auto data(C& c) {
        return c.data();
    }
    template <class C>
    auto data(const C& c) {
        return c.data();
    }
    template <class T, size_t N>
    T* data(T (&array)[N]) {
        return array;
    }

    // --- Iterators that write: `*it = value` adds it somewhere -----------------------------------------

    // What they share: the place where the next value goes moves forward by itself.
    template <class Derived>
    struct __writer {
        typedef output_iterator_tag iterator_category;
        typedef void value_type;

        Derived& operator*() { return static_cast<Derived&>(*this); }
        Derived& operator++() { return static_cast<Derived&>(*this); }
        Derived& operator++(int) { return static_cast<Derived&>(*this); }
    };
    template <class C>
    class back_insert_iterator : public __writer<back_insert_iterator<C>> {
    public:
        explicit back_insert_iterator(C& c) : c_(&c) {}
        back_insert_iterator& operator=(const typename C::value_type& value) {
            c_->push_back(value);
            return *this;
        }
        back_insert_iterator& operator=(typename C::value_type&& value) {
            c_->push_back(move(value));
            return *this;
        }

    private:
        C* c_;
    };
    template <class C>
    back_insert_iterator<C> back_inserter(C& c) {
        return back_insert_iterator<C>(c);
    }
    template <class C>
    class front_insert_iterator : public __writer<front_insert_iterator<C>> {
    public:
        explicit front_insert_iterator(C& c) : c_(&c) {}
        front_insert_iterator& operator=(const typename C::value_type& value) {
            c_->push_front(value);
            return *this;
        }
        front_insert_iterator& operator=(typename C::value_type&& value) {
            c_->push_front(move(value));
            return *this;
        }

    private:
        C* c_;
    };
    template <class C>
    front_insert_iterator<C> front_inserter(C& c) {
        return front_insert_iterator<C>(c);
    }
    template <class C>
    class insert_iterator : public __writer<insert_iterator<C>> {
    public:
        insert_iterator(C& c, typename C::iterator at) : c_(&c), at_(at) {}
        insert_iterator& operator=(const typename C::value_type& value) {
            at_ = c_->insert(at_, value);
            ++at_;
            return *this;
        }
        insert_iterator& operator=(typename C::value_type&& value) {
            at_ = c_->insert(at_, move(value));
            ++at_;
            return *this;
        }

    private:
        C* c_;
        typename C::iterator at_;
    };
    template <class C>
    insert_iterator<C> inserter(C& c, typename C::iterator at) {
        return insert_iterator<C>(c, at);
    }
    template <class T>
    class ostream_iterator : public __writer<ostream_iterator<T>> {
    public:
        ostream_iterator(ostream& out, const char* after = 0) : out_(&out), after_(after) {}
        ostream_iterator& operator=(const T& value) {
            *out_ << value;
            if (after_ != 0) {
                *out_ << after_;
            }
            return *this;
        }

    private:
        ostream* out_;
        const char* after_;
    };

    // Gives each element as one that can be moved from.
    template <class It>
    class move_iterator {
    public:
        typedef It iterator_type;
        typedef __element<It> value_type;

        move_iterator() : at_() {}
        explicit move_iterator(It at) : at_(at) {}

        It base() const { return at_; }
        value_type&& operator*() const { return move(*at_); }
        move_iterator& operator++() {
            ++at_;
            return *this;
        }
        move_iterator operator++(int) {
            move_iterator before = *this;
            ++at_;
            return before;
        }
        bool operator==(const move_iterator& other) const { return at_ == other.at_; }
        bool operator!=(const move_iterator& other) const { return !(at_ == other.at_); }

    private:
        It at_;
    };
    template <class It>
    move_iterator<It> make_move_iterator(It at) {
        return move_iterator<It>(at);
    }
}
)cppi";

}  // namespace

LibraryPart LibraryParts::iterators() noexcept {
    return {LibraryPart::Topic::Iterators, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
