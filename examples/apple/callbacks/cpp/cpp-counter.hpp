#ifndef POLYGLUE_EXAMPLE_CPP_COUNTER_HPP
#define POLYGLUE_EXAMPLE_CPP_COUNTER_HPP

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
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

    void pacing(int64_t step, polyglue::Completion<app::callbacks::Progress> completion) override {
        (void)completion.complete(app::callbacks::Progress([step](int64_t done, int64_t total) { return done + step <= total; }));
    }

    // The label works once until the operation completes, so a second call from the worker reports InvalidState.
    void name(app::callbacks::Label label, std::string text, polyglue::Completion<std::string> completion) override {
        workers.emplace_back([label = std::move(label), text = std::move(text), completion = std::move(completion)]() mutable {
            auto first = label(text);

            try {
                (void)label(text);
                (void)completion.complete(std::string("invoked twice"));
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.complete(error.status() == polyglue::Status::InvalidState ? std::move(first) : std::string("unexpected status"));
            }
        });
    }

    void probe(int64_t steps, std::optional<app::callbacks::Progress> progress, polyglue::Completion<int64_t> completion) override {
        if (!progress) {
            (void)completion.complete(int64_t{-1});
            return;
        }

        count(steps, std::move(*progress), std::move(completion));
    }

    void stack(app::callbacks::Parcel parcel, polyglue::Completion<std::string> completion) override {
        auto named = parcel.label("a");
        const std::scoped_lock lock(storedMutex);
        storedParcel = std::move(parcel);
        (void)completion.complete(std::move(named));
    }

    std::string restack(std::string text) override {
        const std::scoped_lock lock(storedMutex);
        return storedParcel ? storedParcel->label(text) : "";
    }

   private:
    std::mutex storedMutex;
    std::optional<app::callbacks::Parcel> storedParcel;
    std::vector<std::thread> workers;
};

}  // namespace app::callbacks::example

#endif
