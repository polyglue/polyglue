#ifndef CONFORMANCE_PAIRS_CPP_FLOW_PARTNER_HPP
#define CONFORMANCE_PAIRS_CPP_FLOW_PARTNER_HPP

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-counter.hpp"
#include "cpp-model-partner.hpp"
#include "pairs.hpp"

namespace conformance::pairs {

// The partner that C++ implements for async operations and streams. Its work runs on threads that it owns and joins.
class CppFlowPartner final : public FlowPartner::Provider {
   public:
    using Numbers = decltype(std::declval<FlowPartner&>().streamNumbers(0));

    ~CppFlowPartner() override {
        for (auto& worker : storedWorkers) {
            worker.join();
        }
    }

    void answerCount(int32_t value, polyglue::Completion<int32_t> completion) override {
        finish(std::move(completion), value + 1);
    }

    void answerNames(std::vector<std::string> value, polyglue::Completion<std::vector<std::string>> completion) override {
        finish(std::move(completion), storedModels.nextNames(std::move(value)));
    }

    void answerPage(BuyerPage value, polyglue::Completion<BuyerPage> completion) override {
        finish(std::move(completion), storedModels.nextPage(std::move(value)));
    }

    void answerNote(std::optional<std::string> value, polyglue::Completion<std::optional<std::string>> completion) override {
        finish(std::move(completion), storedModels.nextNote(std::move(value)));
    }

    void answerOutcome(polyglue::Result<std::string, Level> value, polyglue::Completion<polyglue::Result<std::string, Level>> completion) override {
        finish(std::move(completion), storedModels.nextOutcome(std::move(value)));
    }

    void answerCounter(std::string label, polyglue::Completion<std::shared_ptr<Counter>> completion) override {
        finish(std::move(completion), std::shared_ptr<Counter>(std::make_shared<CppCounter>(std::move(label), 0)));
    }

    void answerStep(int32_t amount, polyglue::Completion<Step> completion) override {
        finish(std::move(completion), Step([amount](int32_t value) { return value + amount; }));
    }

    void answerNothing(polyglue::Completion<void> completion) override {
        launch([completion = std::move(completion)]() mutable { completion.complete(); });
    }

    void callFromThread(Step step, int32_t value, polyglue::Completion<int32_t> completion) override {
        launch([step = std::move(step), value, completion = std::move(completion)]() mutable { completion.complete(step(value)); });
    }

    void answerAtOnce(int32_t value, polyglue::Completion<int32_t> completion) override {
        completion.complete(value);
    }

    void answerWhenOpen(int32_t value, polyglue::Completion<int32_t> completion) override {
        // clang-format off
        launch([this, value, completion = std::move(completion)]() mutable {
            {
                std::unique_lock lock(storedMutex);
                storedOpened.wait(lock, [this] { return storedPermits > 0; });
                --storedPermits;
            }

            completion.complete(value);
        });
        // clang-format on
    }

    void open() override {
        {
            const std::lock_guard lock(storedMutex);
            ++storedPermits;
        }

        storedOpened.notify_one();
    }

    void fail(polyglue::Completion<int32_t> completion) override {
        launch([completion = std::move(completion)]() mutable { completion.fail(polyglue::Status::ProviderFailed); });
    }

    void runEndlessly(polyglue::CancellationToken token, polyglue::Completion<int32_t> completion) override {
        storedRunning = true;
        // clang-format off
        launch([this, token = std::move(token), completion = std::move(completion)]() mutable {
            while (!token.requested()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }

            completion.fail(polyglue::Status::Cancelled);
            storedRunning = false;
        });
        // clang-format on
    }

    bool isRunning() override {
        return storedRunning;
    }

    Numbers streamNumbers(int32_t count) override {
        return stream(count, polyglue::Status::Ok);
    }

    Numbers streamEndlessly() override {
        auto [producer, source] = Numbers::create();
        storedStreaming = true;
        storedProduced = 0;
        // clang-format off
        launch([this, producer = std::move(producer)]() mutable {
            while (producer.send(storedProduced) == polyglue::Status::Ok) {
                ++storedProduced;
            }

            storedStreaming = false;
        });
        // clang-format on
        return std::move(source);
    }

    bool isStreaming() override {
        return storedStreaming;
    }

    int32_t producedCount() override {
        return storedProduced;
    }

    Numbers streamAndFail() override {
        return stream(2, polyglue::Status::ProviderFailed);
    }

   private:
    template <typename Work>
    void launch(Work work) {
        const std::lock_guard lock(storedWorkersMutex);
        storedWorkers.emplace_back(std::move(work));
    }

    template <typename T>
    void finish(polyglue::Completion<T> completion, T value) {
        launch([completion = std::move(completion), value = std::move(value)]() mutable { completion.complete(value); });
    }

    Numbers stream(int32_t count, polyglue::Status end) {
        auto [producer, source] = Numbers::create();
        // clang-format off
        launch([count, end, producer = std::move(producer)]() mutable {
            for (int32_t number = 0; number < count; ++number) {
                if (producer.send(number) != polyglue::Status::Ok) {
                    return;
                }
            }

            producer.end(end);
        });
        // clang-format on
        return std::move(source);
    }

    CppModelPartner storedModels;
    std::mutex storedMutex;
    std::condition_variable storedOpened;
    int storedPermits = 0;
    std::atomic<bool> storedRunning = false;
    std::atomic<bool> storedStreaming = false;
    std::atomic<int32_t> storedProduced = 0;
    std::mutex storedWorkersMutex;
    std::vector<std::thread> storedWorkers;
};

}  // namespace conformance::pairs

#endif
