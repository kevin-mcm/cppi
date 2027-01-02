// plant() says if there was room, and nobody looks at it.
#include <iostream>

[[nodiscard]] bool plant(int row) {
    return row < 3;
}

int main() {
    plant(5);
    std::cout << "planted\n";
}
