#include <cassert>
#include <iostream>
#define TWICE(x) ((x) * 2)
#define TEXT(x) #x
#define JOIN(a, b) a##b
#define ALL(first, ...) first, __VA_ARGS__
#if defined(TWICE) && __cplusplus >= 201103L || !JOIN(1, 0)
int numbers[] = {ALL(1, 2, TWICE(3))};
#elif __has_include(<vector>)
int numbers[3];
#else
#error no numbers
#endif
#undef TWICE
int main() {
    int JOIN(ha, y) = numbers[2] + __LINE__;
    assert(hay > 0);
    std::cout << TEXT(hay + 1) << hay;
}
