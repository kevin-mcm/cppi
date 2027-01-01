// Two threads share a basket: the mutex lets only one of them use it at a time.
#include <iostream>
#include <mutex>
#include <thread>

int basket = 0;
std::mutex door;

void carry(int loads) {
    for (int i = 0; i < loads; ++i) {
        std::lock_guard<std::mutex> lock(door);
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
