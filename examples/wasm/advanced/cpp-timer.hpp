#ifndef APP_ADVANCED_CPP_TIMER_HPP
#define APP_ADVANCED_CPP_TIMER_HPP

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "advanced.hpp"
#include "cpp-errand.hpp"
#include "stream-pump.hpp"

namespace app::advanced::fixture {

// Answers at once for a positive size and otherwise keeps the operation open, so only the caller's cancellation can end it.
class CppTimer final : public Timer::Provider {
   public:
    int32_t probe(int32_t size, polyglue::CancellationToken cancellation) override {
        return cancellation.requested() ? -1 : size;
    }

    void wait(int32_t size, polyglue::CancellationToken cancellation, polyglue::Completion<int32_t> completion) override {
        if (size > 0) {
            (void)completion.complete(size);
            return;
        }

        storedToken.emplace(std::move(cancellation));
        storedPending.emplace(std::move(completion));
    }

    void noticeLater(polyglue::WeakRef<Darkroom> darkroom, polyglue::Completion<polyglue::WeakRef<Darkroom>> completion) override {
        (void)completion.complete(std::move(darkroom));
    }

    void regroupLater(polyglue::WeakRef<Darkroom> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        crowd.lead = polyglue::Result<polyglue::WeakRef<Darkroom>, std::string>::success(std::move(lead));
        (void)completion.complete(std::move(crowd));
    }

    // WebAssembly has no worker threads, so a coroutine awaits the JavaScript retoucher and completes when its promise settles.
    void relayLater(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Darkroom> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        CppTimer::relay(std::move(retoucher), std::move(lead), std::move(crowd), std::move(completion));
    }

    // The pump offers each member as the reader asks for it, so the stream needs no thread in WebAssembly.
    polyglue::StreamSource<polyglue::WeakRef<Darkroom>, detail::StreamWeakRefAdvancedDarkroomCodec> members(Crowd crowd) override {
        return StreamPump<polyglue::WeakRef<Darkroom>, detail::StreamWeakRefAdvancedDarkroomCodec>::start(std::move(crowd.members));
    }

    polyglue::StreamSource<Crowd, detail::StreamAdvancedCrowdCodec> crowds(Crowd crowd) override {
        return StreamPump<Crowd, detail::StreamAdvancedCrowdCodec>::start({crowd, crowd});
    }

    polyglue::StreamSource<polyglue::WeakRef<Darkroom>, detail::StreamWeakRefAdvancedDarkroomCodec> relayMembers(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->members(std::move(crowd));
    }

    polyglue::StreamSource<Crowd, detail::StreamAdvancedCrowdCodec> relayCrowds(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->crowds(std::move(crowd));
    }

    // Ending a stream needs no demand, so the producer fails it at once.
    decltype(std::declval<Timer&>().broken()) broken() override {
        auto [producer, source] = decltype(std::declval<Timer&>().broken())::create();
        (void)producer.fail(polyglue::Status::ProviderFailed, "The timer is broken");
        return std::move(source);
    }

    void linger(int32_t size, polyglue::Completion<int32_t> completion) override {
        if (size > 0) {
            (void)completion.complete(size);
            return;
        }

        storedLingering.emplace(std::move(completion));
    }

   private:
    static Errand relay(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Darkroom> lead, Crowd crowd, polyglue::Completion<Crowd> completion) {
        try {
            auto regrouped = co_await retoucher->regroupLater(std::move(lead), std::move(crowd));
            (void)completion.complete(std::move(regrouped));
        } catch (const polyglue::RuntimeError& error) {
            (void)completion.fail(error.status());
        }
    }

    std::optional<polyglue::CancellationToken> storedToken;
    std::optional<polyglue::Completion<int32_t>> storedPending;
    std::optional<polyglue::Completion<int32_t>> storedLingering;
};

}  // namespace app::advanced::fixture

#endif
