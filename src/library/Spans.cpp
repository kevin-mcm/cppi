/// @file Spans.cpp
/// @brief The part of the library about std::span.
///
/// @author kevin-mcm
/// @date 2027-01-01

#include "library/LibraryParts.hpp"

#include <array>

namespace cppi::library {

namespace {

constexpr auto kNames = std::to_array<std::string_view>({
    "dynamic_extent",
    "span",
});

constexpr auto kUses = std::to_array<LibraryPart::Topic>({LibraryPart::Topic::Types});

constexpr std::string_view kSource = R"cppi(
namespace std {
    // --- std::span (C++20): elements one after another that something else keeps ------------

    const unsigned long dynamic_extent = -1;

    // The elements that `data()` and `size()` of a container tell.
    template <class C>
    concept __contiguous = requires(C& c) {
        c.data() + c.size();
    };

    template <class T, unsigned long Extent = dynamic_extent>
    class span {
    public:
        typedef T element_type;
        typedef remove_cv_t<T> value_type;
        typedef T* iterator;
        typedef std::reverse_iterator<T*> reverse_iterator;
        typedef int size_type;

        constexpr span() : data_(0), size_(0) {}
        constexpr span(T* first, int count) : data_(first), size_(count) {}
        constexpr span(T* first, T* last) : data_(first), size_(last - first) {}
        template <int N>
        constexpr span(T (&elements)[N]) : data_(elements), size_(N) {}
        template <__contiguous C>
            requires requires(C& c, T* p) { p = c.data(); }
        constexpr span(C& elements) : data_(elements.data()), size_(elements.size()) {}
        template <__contiguous C>
            requires requires(const C& c, T* p) { p = c.data(); }
        constexpr span(const C& elements) : data_(elements.data()), size_(elements.size()) {}

        constexpr int size() const { return size_; }
        constexpr int size_bytes() const { return size_ * sizeof(T); }
        constexpr bool empty() const { return size_ == 0; }
        constexpr T* data() const { return data_; }
        constexpr T& operator[](int i) const {
            __cppi_check_index(i, size_);
            return data_[i];
        }
        constexpr T& front() const { return (*this)[0]; }
        constexpr T& back() const { return (*this)[size_ - 1]; }
        constexpr T* begin() const { return data_; }
        constexpr T* end() const { return data_ + size_; }
        constexpr reverse_iterator rbegin() const { return reverse_iterator(end()); }
        constexpr reverse_iterator rend() const { return reverse_iterator(begin()); }
        constexpr span<T> first(int count) const { return subspan(0, count); }
        constexpr span<T> last(int count) const { return subspan(size_ - count, count); }
        constexpr span<T> subspan(int from, int count = -1) const {
            const int taken = count < 0 ? size_ - from : count;
            __cppi_check_index(from, size_ + 1);
            __cppi_check_index(from + taken, size_ + 1);
            return span<T>(data_ + from, taken);
        }

    private:
        T* data_;
        int size_;
    };
    template <class T, int N>
    span(T (&)[N]) -> span<T, N>;
    template <class T>
    span(T*, int) -> span<T>;
    template <class T>
    span(T*, T*) -> span<T>;
    template <__contiguous C>
    span(C&) -> span<remove_reference_t<decltype(*declval<C&>().data())>>;
    template <__contiguous C>
    span(const C&) -> span<remove_reference_t<decltype(*declval<const C&>().data())>>;
}
)cppi";

}  // namespace

LibraryPart LibraryParts::spans() noexcept {
    return {LibraryPart::Topic::Spans, kSource, kNames, nullptr, kUses};
}

}  // namespace cppi::library
