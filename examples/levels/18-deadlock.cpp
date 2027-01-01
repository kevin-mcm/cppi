// Each thread holds what the other one waits for. std::scoped_lock takes both at once.
#include <chrono>
#include <mutex>
#include <thread>

std::mutex barn;
std::mutex mill;

void store() {
    std::lock_guard<std::mutex> first(barn);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    std::lock_guard<std::mutex> second(mill);
}

void grind() {
    std::lock_guard<std::mutex> first(mill);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    std::lock_guard<std::mutex> second(barn);
}

int main() {
    std::thread worker(store);
    grind();
    worker.join();
}
