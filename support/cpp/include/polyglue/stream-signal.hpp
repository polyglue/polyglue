#ifndef POLYGLUE_STREAM_SIGNAL_HPP
#define POLYGLUE_STREAM_SIGNAL_HPP

#include <polyglue/stream.h>
#include <polyglue/status-code.hpp>

#include <condition_variable>
#include <memory>
#include <mutex>
#include <polyglue/runtime-error.hpp>

namespace polyglue::detail {

// A stream wakeup is shared between the waiter and the runtime notification, so a late wakeup never touches freed memory.
class StreamSignal {
   public:
    using Watch = polyglue_status (*)(polyglue_token, polyglue_notification*);

    static void wait(polyglue_token ticket, Watch watch) {
        auto signal = std::make_shared<StreamSignal>();
        auto owned = std::make_unique<std::shared_ptr<StreamSignal>>(signal);
        polyglue_notification notification{owned.get(), wake, destroy};
        const auto status = StatusCode::from(watch(ticket, &notification));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        (void)owned.release();
        std::unique_lock lock(signal->storedMutex);
        signal->changed.wait(lock, [&signal] { return signal->storedReady; });
    }

   private:
    static void POLYGLUE_CALL wake(void* data) noexcept {
        auto& signal = **static_cast<std::shared_ptr<StreamSignal>*>(data);

        {
            const std::lock_guard lock(signal.storedMutex);
            signal.storedReady = true;
        }

        signal.changed.notify_all();
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        const std::unique_ptr<std::shared_ptr<StreamSignal>> owned(static_cast<std::shared_ptr<StreamSignal>*>(data));
    }

    std::mutex storedMutex;
    std::condition_variable changed;
    bool storedReady = false;
};

}  // namespace polyglue::detail

#endif
