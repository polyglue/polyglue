#ifndef CONFORMANCE_PAIRS_CPP_FLOW_PARTNER_HPP
#define CONFORMANCE_PAIRS_CPP_FLOW_PARTNER_HPP

#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <pairs/BuyerPage.hpp>
#include <pairs/Counter.hpp>
#include <pairs/FlowPartner.hpp>
#include <pairs/Level.hpp>
#include <pairs/Step.hpp>
#include <queue>
#include <string>
#include <utility>
#include <vector>

#include "cpp-counter.hpp"
#include "cpp-model-partner.hpp"
#include "cpp-worker.hpp"

namespace conformance::pairs {

// The partner that C++ implements for async operations and streams. Its worker does the work outside the calls.
class CppFlowPartner final : public FlowPartner {
   public:
    using Numbers = decltype(std::declval<FlowPartner&>().streamNumbers(0));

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
        storedWorker.launch([completion = std::move(completion)]() mutable { completion.complete(); });
    }

    void callFromThread(Step step, int32_t value, polyglue::Completion<int32_t> completion) override {
        storedWorker.launch([step = std::move(step), value, completion = std::move(completion)]() mutable { completion.complete(step(value)); });
    }

    void answerAtOnce(int32_t value, polyglue::Completion<int32_t> completion) override {
        completion.complete(value);
    }

    void answerWhenOpen(int32_t value, polyglue::Completion<int32_t> completion) override {
        {
            const std::lock_guard lock(storedMutex);

            if (storedPermits == 0) {
                storedWaiting.emplace(value, std::move(completion));
                return;
            }

            --storedPermits;
        }

        finish(std::move(completion), value);
    }

    void open() override {
        std::optional<Waiting> waiting;

        {
            const std::lock_guard lock(storedMutex);

            if (storedWaiting.empty()) {
                ++storedPermits;
                return;
            }

            waiting.emplace(std::move(storedWaiting.front()));
            storedWaiting.pop();
        }

        finish(std::move(waiting->second), waiting->first);
    }

    void fail(polyglue::Completion<int32_t> completion) override {
        storedWorker.launch([completion = std::move(completion)]() mutable { completion.fail(polyglue::Status::ProviderFailed); });
    }

    void runEndlessly(polyglue::Completion<int32_t> completion) override {
        const std::lock_guard lock(storedMutex);
        storedEndless.emplace(std::move(completion));
    }

    // The completion runs outside the lock, because it can run code of the caller.
    void stop() override {
        std::optional<polyglue::Completion<int32_t>> ended;

        {
            const std::lock_guard lock(storedMutex);

            if (!storedEndless) {
                return;
            }

            ended.emplace(std::move(*storedEndless));
            storedEndless.reset();
        }

        // A caller that cancelled its call no longer takes the answer.
        (void)ended->complete(0);
    }

    bool isRunning() override {
        const std::lock_guard lock(storedMutex);
        return storedEndless.has_value();
    }

    Numbers streamNumbers(int32_t count) override {
        return stream(count, polyglue::Status::Ok);
    }

    Numbers streamEndlessly() override {
        auto [producer, source] = Numbers::create();
        storedStreaming = true;
        storedProduced = 0;
        storedWorker.sendNumbers(std::move(producer), std::numeric_limits<int32_t>::max(), [this](int32_t count) { storedProduced = count; }, [this](auto&) { storedStreaming = false; });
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
    using Waiting = std::pair<int32_t, polyglue::Completion<int32_t>>;

    template <typename T>
    void finish(polyglue::Completion<T> completion, T value) {
        storedWorker.launch([completion = std::move(completion), value = std::move(value)]() mutable { completion.complete(value); });
    }

    Numbers stream(int32_t count, polyglue::Status end) {
        auto [producer, source] = Numbers::create();
        storedWorker.sendNumbers(std::move(producer), count, [](int32_t) {}, [end](auto& sender) { sender.end(end); });
        return std::move(source);
    }

    CppModelPartner storedModels;
    std::mutex storedMutex;
    std::queue<Waiting> storedWaiting;
    int storedPermits = 0;
    std::optional<polyglue::Completion<int32_t>> storedEndless;
    std::atomic<bool> storedStreaming = false;
    std::atomic<int32_t> storedProduced = 0;
    CppWorker storedWorker;
};

}  // namespace conformance::pairs

#endif
