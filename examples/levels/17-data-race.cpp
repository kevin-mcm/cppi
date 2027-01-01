// The same basket without a mutex: real C++ may lose some of the loads.
#include <iostream>
#include <thread>

int basket = 0;

void carry(int loads) {
    for (int i = 0; i < loads; ++i) {
        ++basket;
    }
}

int main() {
    std::thread hen(carry, 3);
    std::thread cow(carry, 4);
    hen.join();
    cow.join();
    std::cout << "basket: " << basket << std::endl;
}
