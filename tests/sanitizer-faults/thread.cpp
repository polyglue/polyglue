#include <thread>

// This program must fail under ThreadSanitizer with a data race on an unsynchronized counter.
int counter = 0;

int main() {
    std::thread first([] { ++counter; });
    std::thread second([] { ++counter; });
    first.join();
    second.join();
    return counter == 3;
}
