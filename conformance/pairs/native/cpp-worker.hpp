#ifndef CONFORMANCE_PAIRS_CPP_WORKER_HPP
#define CONFORMANCE_PAIRS_CPP_WORKER_HPP

#include <chrono>
#include <cstdint>
#include <mutex>
#include <polyglue/status.hpp>
#include <thread>
#include <utility>
#include <vector>

namespace conformance::pairs {

// Does the work of the C++ partner on threads that it owns and joins.
class CppWorker {
   public:
    ~CppWorker() {
        for (auto& thread : storedThreads) {
            thread.join();
        }
    }

    template <typename Work>
    void launch(Work work) {
        const std::lock_guard lock(storedMutex);
        storedThreads.emplace_back(std::move(work));
    }

    // Calls the step every millisecond until it answers true.
    template <typename Step>
    void repeat(Step step) {
        // clang-format off
        launch([step = std::move(step)]() mutable {
            while (!step()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        });
        // clang-format on
    }

    // Sends the numbers from zero to the reader of a stream and reports how many it sent. The last step gets the producer after the last number or once the reader cancels.
    template <typename Producer, typename Sent, typename Finish>
    void sendNumbers(Producer producer, int32_t count, Sent sent, Finish finish) {
        // clang-format off
        launch([producer = std::move(producer), count, sent = std::move(sent), finish = std::move(finish)]() mutable {
            for (int32_t number = 0; number < count && producer.send(number) == polyglue::Status::Ok; ++number) {
                sent(number + 1);
            }

            finish(producer);
        });
        // clang-format on
    }

   private:
    std::mutex storedMutex;
    std::vector<std::thread> storedThreads;
};

}  // namespace conformance::pairs

#endif
