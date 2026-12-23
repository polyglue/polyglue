#ifndef CONFORMANCE_PAIRS_CPP_FLOW_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_FLOW_CONSUMER_HPP

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-model-equality.hpp"
#include "cpp-model-partner.hpp"
#include "cpp-recorder.hpp"
#include "pairs.hpp"

namespace conformance::pairs {

// Awaits the operations and reads the streams of a partner from C++ and records each passed case.
class CppFlowConsumer {
   public:
    CppFlowConsumer(std::shared_ptr<FlowPartner> partner, std::string provider) : storedPartner(std::move(partner)), storedRecorder(std::move(provider)) {}

    void verify() const {
        verifyCategories();
        verifyThread();
        verifyCompletion();
        verifyCancellation();
        verifyEnds();
        verifyDemand();
    }

   private:
    void verifyCategories() const {
        using Outcome = polyglue::Result<std::string, Level>;
        CppModelPartner rules;
        const std::vector<std::string> names{"a", "b"};
        const BuyerPage page{{Buyer{"a", Level::Low}}, 41};
        const std::optional<std::string> note;
        const auto outcome = Outcome::success("fine");
        const bool values = storedPartner->answerCount(5).get() == 6 && storedPartner->answerNames(names).get() == rules.nextNames(names) && storedPartner->answerPage(page).get() == rules.nextPage(page);
        const bool wrapped = storedPartner->answerNote(note).get() == rules.nextNote(note) && CppModelEquality::same(storedPartner->answerOutcome(outcome).get(), rules.nextOutcome(outcome));
        const bool references = storedPartner->answerCounter("late").get()->add(6) == 6 && storedPartner->answerStep(30).get()(3) == 33;
        storedPartner->answerNothing().get();
        requireAsync(values && wrapped && references, "every-return-category");
    }

    void verifyThread() const {
        std::thread::id thread;
        // clang-format off
        const Step step = [&thread](int32_t value) {
            thread = std::this_thread::get_id();
            return value + 10;
        };
        // clang-format on
        const bool answered = storedPartner->callFromThread(step, 8).get() == 18;
        storedRecorder.require(answered && thread != std::thread::id() && thread != std::this_thread::get_id(), "callbacks.callback.thread-affinity", "callback-and-stream");
    }

    void verifyCompletion() const {
        requireAsync(storedPartner->answerAtOnce(7).get() == 7, "inline-completion");
        auto delayed = storedPartner->answerWhenOpen(8);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        const bool early = delayed.await_ready();
        storedPartner->open();
        requireAsync(!early && delayed.get() == 8, "delayed-completion");
        requireAsync(CppRecorder::failure([this] { storedPartner->fail().get(); }) == polyglue::Status::ProviderFailed, "error");
    }

    void verifyCancellation() const {
        requireAsync(cancels(true) && cancels(false), "cancellation");
    }

    // Runs the endless operation until it is cancelled, through its call and then its token, or through the token alone.
    bool cancels(bool throughCall) const {
        polyglue::CancellationSource source;
        auto endless = storedPartner->runEndlessly(source.token());
        const bool started = becomes([this] { return storedPartner->isRunning(); });

        if (throughCall) {
            endless.cancel();
        } else {
            source.cancel();
        }

        const auto status = CppRecorder::failure([&endless] { endless.get(); });
        source.cancel();
        return started && status == polyglue::Status::Cancelled && becomes([this] { return !storedPartner->isRunning(); });
    }

    void verifyEnds() const {
        auto numbers = storedPartner->streamNumbers(100).subscribe();
        requireStream(readsNumbers(numbers, 0, 100), "ordering");
        const bool ended = !numbers.next();
        auto broken = storedPartner->streamAndFail().subscribe();
        int32_t count = 0;
        // clang-format off
        const auto status = CppRecorder::failure([&broken, &count] {
            while (broken.next() == count) {
                ++count;
            }
        });
        // clang-format on
        requireStream(ended && count <= 2 && status == polyglue::Status::ProviderFailed, "terminal-state");
    }

    void verifyDemand() const {
        auto endless = storedPartner->streamEndlessly().subscribe();
        endless.request(2);
        const bool ahead = staysClose(2);
        requireStream(ahead && readsNumbers(endless, 0, 2), "backpressure");
        bool slow = true;

        for (int32_t number = 2; number < 6; ++number) {
            slow = slow && readsNumbers(endless, number, number + 1) && staysClose(number + 1);
        }

        requireStream(slow, "slow-consumer");
        const bool streamed = storedPartner->isStreaming();
        endless.cancel();
        requireStream(streamed && becomes([this] { return !storedPartner->isStreaming(); }), "cancellation");
    }

    template <typename Subscription>
    static bool readsNumbers(Subscription& subscription, int32_t first, int32_t end) {
        for (int32_t number = first; number < end; ++number) {
            if (subscription.next() != number) {
                return false;
            }
        }

        return true;
    }

    // The partner can be at most two numbers ahead of the requests, whatever time the reader takes.
    bool staysClose(int32_t requested) const {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        return storedPartner->producedCount() <= requested + 2;
    }

    // Waits up to ten seconds until the condition holds.
    template <typename Condition>
    static bool becomes(const Condition& condition) {
        for (int patience = 10000; patience > 0; --patience) {
            if (condition()) {
                return true;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return false;
    }

    void requireAsync(bool condition, const std::string& name) const {
        storedRecorder.require(condition, "async.async." + name, "async");
    }

    void requireStream(bool condition, const std::string& name) const {
        storedRecorder.require(condition, "streams.stream." + name, "callback-and-stream");
    }

    std::shared_ptr<FlowPartner> storedPartner;
    CppRecorder storedRecorder;
};

}  // namespace conformance::pairs

#endif
