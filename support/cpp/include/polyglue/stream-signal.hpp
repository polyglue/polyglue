#ifndef POLYGLUE_STREAM_SIGNAL_HPP
#define POLYGLUE_STREAM_SIGNAL_HPP

#include <polyglue/stream.h>

#include <condition_variable>
#include <memory>
#include <mutex>
#include <polyglue/runtime-call.hpp>
#include <polyglue/status.hpp>

namespace polyglue::detail {

// A stream wakeup is shared between the waiter and the runtime notification, so a late wakeup never touches freed memory.
class StreamSignal {
   public:
    using Watch = abi::Status (*)(abi::Token, abi::Notification*, abi::ErrorDetails**);

    static void wait(abi::Token ticket, Watch watch) {
        auto signal = std::make_shared<StreamSignal>();
        auto owned = std::make_unique<std::shared_ptr<StreamSignal>>(signal);
        abi::Notification notification{owned.get(), wake, destroy};
        RuntimeCall runtime;
        runtime.require(watch(ticket, &notification, runtime.details()));
        (void)owned.release();
        std::unique_lock lock(signal->storedMutex);
        signal->changed.wait(lock, [&signal] { return signal->storedReady; });
    }

   private:
    static void POLYGLUE_CALL wake(void* data) noexcept { (*static_cast<std::shared_ptr<StreamSignal>*>(data))->notify(); }

    // The runtime drops a watch unrun when this side ends or cancels the stream from another thread, so the waiter wakes then too and finds the stream over.
    static void POLYGLUE_CALL destroy(void* data) noexcept {
        const std::unique_ptr<std::shared_ptr<StreamSignal>> owned(static_cast<std::shared_ptr<StreamSignal>*>(data));
        (*owned)->notify();
    }

    void notify() noexcept {
        {
            const std::lock_guard lock(storedMutex);
            storedReady = true;
        }

        changed.notify_all();
    }

    std::mutex storedMutex;
    std::condition_variable changed;
    bool storedReady = false;
};

}  // namespace polyglue::detail

#endif
