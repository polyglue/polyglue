#ifndef CONFORMANCE_PAIRS_CPP_WORKER_HPP
#define CONFORMANCE_PAIRS_CPP_WORKER_HPP

#include <emscripten.h>

#include <cstdint>
#include <memory>
#include <utility>

#include "cpp-number-pump.hpp"

namespace conformance::pairs {

// Does the work of the C++ partner in later turns of the event loop, because WebAssembly has no threads here.
class CppWorker {
   public:
    template <typename Work>
    static void launch(Work work) {
        auto owned = std::make_unique<Work>(std::move(work));
        emscripten_async_call(perform<Work>, owned.release(), 1);
    }

    // Calls the step every millisecond until it answers true.
    template <typename Step>
    static void repeat(Step step) {
        // clang-format off
        launch([step = std::move(step)]() mutable {
            if (!step()) {
                repeat(std::move(step));
            }
        });
        // clang-format on
    }

    // Sends the numbers from zero to the reader of a stream and reports how many it sent. The last step gets the producer after the last number or once the reader cancels.
    template <typename Producer, typename Sent, typename Finish>
    static void sendNumbers(Producer producer, int32_t count, Sent sent, Finish finish) {
        std::make_shared<CppNumberPump<Producer, Sent, Finish>>(std::move(producer), count, std::move(sent), std::move(finish))->offer();
    }

   private:
    template <typename Work>
    static void perform(void* data) {
        const std::unique_ptr<Work> work(static_cast<Work*>(data));
        (*work)();
    }
};

}  // namespace conformance::pairs

#endif
