/// @file Sequences.cpp
/// @brief The part of the library about std::array.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "array",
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
        typedef T& reference;
        typedef const T& const_reference;
        typedef std::reverse_iterator<T*> reverse_iterator;
        typedef std::reverse_iterator<const T*> const_reverse_iterator;
        typedef int size_type;
        typedef void __container;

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
        T* data() { return __elems; }
        const T* data() const { return __elems; }
        T* begin() { return __elems; }
        T* end() { return __elems + N; }
        const T* begin() const { return __elems; }
        const T* end() const { return __elems + N; }
        const T* cbegin() const { return __elems; }
        const T* cend() const { return __elems + N; }
        reverse_iterator rbegin() { return reverse_iterator(end()); }
        reverse_iterator rend() { return reverse_iterator(begin()); }
        const_reverse_iterator rbegin() const { return const_reverse_iterator(end()); }
        const_reverse_iterator rend() const { return const_reverse_iterator(begin()); }
        void fill(const T& value) {
            for (int i = 0; i < N; ++i) {
                __elems[i] = value;
            }
        }
        void swap(array<T, N>& other) { std::swap(*this, other); }
    };
    template <class T, class... Rest>
    array(T, Rest...) -> array<T, 1 + sizeof...(Rest)>;
}
)cppi";

}  // namespace

LibraryPart LibraryParts::sequences() noexcept {
    return {LibraryPart::Topic::Sequences, kSource, kNames, nullptr, {}};
}

}  // namespace cppi::library
