#ifndef POLYGLUE_DART_WAITER_HPP
#define POLYGLUE_DART_WAITER_HPP

#include <polyglue/abi.h>

#include <condition_variable>
#include <mutex>

namespace polyglue::dart {

// Holds a native thread until the isolate has run the call it queued, then hands it the status the isolate reported.
class Waiter {
   public:
    void signal(Status status) noexcept {
        // The caller owns the waiter and destroys it as soon as it sees the result, so the notification ends before the lock opens.
        const std::lock_guard lock(storedMutex);
        storedStatus = status;
        storedDone = true;
        storedCondition.notify_one();
    }

    Status wait() noexcept {
        std::unique_lock lock(storedMutex);
        storedCondition.wait(lock, [this] { return storedDone; });
        return storedStatus;
    }

   private:
    std::mutex storedMutex;
    std::condition_variable storedCondition;
    bool storedDone = false;
    Status storedStatus = Status::Ok;
};

}  // namespace polyglue::dart

#endif
