// One function for any number of baskets, whatever they hold.
#include <iostream>

template <typename... Baskets>
auto total(Baskets... baskets) {
    return (baskets + ... + 0);
}

int main() {
    std::cout << total(3, 4, 5) << ' ' << total(1.5, 2) << ' ' << total() << '\n';
}
