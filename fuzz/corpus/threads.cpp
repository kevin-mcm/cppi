#include <condition_variable>
#include <iostream>
#include <thread>
std::mutex door;
std::condition_variable bell;
std::atomic<int> cows{0};
bool open = false;
void wait(int hay) {
    std::unique_lock<std::mutex> lock(door);
    bell.wait(lock, [] { return open; });
    cows += hay;
}
int main() {
    std::thread ana(wait, 2);
    {
        std::lock_guard<std::mutex> lock(door);
        open = true;
    }
    bell.notify_all();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    ana.join();
    std::cout << cows;
}
