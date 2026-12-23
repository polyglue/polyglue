#include <atomic>
#include <cstdlib>
#include <polyglue/dart-waiter.hpp>
#include <thread>

namespace polyglue::test {

// Every call of a loop puts its waiter at the same stack address, so a notification that outlives one waiter would reach the next one and lose its result.
class DartWaiterTest {
   public:
    static bool run() {
        DartWaiterTest test;
        std::thread isolate([&test] { test.answer(); });
        int answered = 0;

        for (int call = 0; call < calls; ++call) {
            dart::Waiter waiter;
            test.storedWaiting.store(&waiter, std::memory_order_release);
            answered += waiter.wait() == Status::Cancelled ? 1 : 0;
        }

        isolate.join();
        return answered == calls;
    }

   private:
    static constexpr int calls = 50000;

    void answer() {
        for (int call = 0; call < calls; ++call) {
            dart::Waiter* waiter = nullptr;

            while ((waiter = storedWaiting.exchange(nullptr, std::memory_order_acquire)) == nullptr) {
                std::this_thread::yield();
            }

            waiter->signal(Status::Cancelled);
        }
    }

    std::atomic<dart::Waiter*> storedWaiting{nullptr};
};

}  // namespace polyglue::test

int main() {
    return polyglue::test::DartWaiterTest::run() ? EXIT_SUCCESS : EXIT_FAILURE;
}
