#ifndef POLYGLUE_EXAMPLE_CPP_COUNTER_HPP
#define POLYGLUE_EXAMPLE_CPP_COUNTER_HPP

#include <cstdint>
#include <thread>
#include <utility>
#include <vector>

#include "callbacks.hpp"

namespace app::callbacks::example {

// Counts on its own worker threads, so the Swift closure of a count is called after the call that started it returned.
class CppCounter final : public app::callbacks::Counter::Provider {
   public:
    CppCounter() = default;
    CppCounter(const CppCounter&) = delete;
    CppCounter& operator=(const CppCounter&) = delete;

    ~CppCounter() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    void count(int64_t steps, app::callbacks::Progress progress, polyglue::Completion<int64_t> completion) override {
        workers.emplace_back([steps, progress = std::move(progress), completion = std::move(completion)]() mutable {
            int64_t done = 0;

            while (done < steps && progress(done + 1, steps)) {
                ++done;
            }

            (void)completion.complete(done);
        });
    }

   private:
    std::vector<std::thread> workers;
};

}  // namespace app::callbacks::example

#endif
