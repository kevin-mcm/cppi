// A receipt with its columns in line.
#include <format>
#include <iostream>
#include <string>

struct Line {
    std::string product;
    int units;
    double price;
};

int main() {
    const Line lines[] = {{"corn", 3, 1.5}, {"milk", 12, 0.95}, {"eggs", 24, 0.2}};
    double total = 0;
    for (const auto& [product, units, price] : lines) {
        std::cout << std::format("{:<6}{:>4}{:>8.2f}\n", product, units, units * price);
        total += units * price;
    }
    std::cout << std::format("{:*^18}\n", std::format(" {:.2f} ", total));
}
