#ifndef APP_ADVANCED_CPP_TIMER_HPP
#define APP_ADVANCED_CPP_TIMER_HPP

#include <advanced/Crowd.hpp>
#include <advanced/Darkroom.hpp>
#include <advanced/Retoucher.hpp>
#include <advanced/Timer.hpp>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <polyglue/async-callback.hpp>
#include <polyglue/task.hpp>
#include <string>
#include <utility>
#include <vector>

#include "stream-pump.hpp"

namespace app::advanced::fixture {

// Answers at once for a positive size and otherwise keeps the operation open, so only the caller's cancellation can end it.
class CppTimer final : public Timer {
   public:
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
        relay(std::move(retoucher), std::move(lead), std::move(crowd)).start(std::move(completion));
    }

    // The pump offers each member as the reader asks for it, so the stream needs no thread in WebAssembly.
    polyglue::StreamSource<polyglue::WeakRef<Darkroom>> members(Crowd crowd) override {
        return StreamPump<polyglue::WeakRef<Darkroom>>::start(std::move(crowd.members));
    }

    polyglue::StreamSource<Crowd> crowds(Crowd crowd) override {
        return StreamPump<Crowd>::start({crowd, crowd});
    }

    polyglue::StreamSource<polyglue::WeakRef<Darkroom>> relayMembers(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->members(std::move(crowd));
    }

    polyglue::StreamSource<Crowd> relayCrowds(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->crowds(std::move(crowd));
    }

    // Ending a stream needs no demand, so the producer fails it at once.
    polyglue::StreamSource<int64_t> broken() override {
        auto [producer, source] = polyglue::StreamSource<int64_t>::create();
        (void)producer.fail(polyglue::Status::ProviderFailed, "The timer is broken");
        return std::move(source);
    }

    void linger(int32_t size, polyglue::Completion<int32_t> completion) override {
        stay([this](polyglue::Completion<void> waiting) { storedWaiting.push_back(std::move(waiting)); }, size).start(std::move(completion));
    }

    int32_t lingering() override {
        return static_cast<int32_t>(std::ranges::count_if(storedWaiting, [](const auto& waiting) { return !waiting.cancelled(); }));
    }

   private:
    static polyglue::Task<int32_t> stay(polyglue::AsyncCallback<void()> wait, int32_t size) {
        if (size <= 0) {
            co_await wait();
        }

        co_return size;
    }

    static polyglue::Task<Crowd> relay(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Darkroom> lead, Crowd crowd) { co_return co_await retoucher->regroupLater(std::move(lead), std::move(crowd)); }

    std::vector<polyglue::Completion<void>> storedWaiting;
};

}  // namespace app::advanced::fixture

#endif
