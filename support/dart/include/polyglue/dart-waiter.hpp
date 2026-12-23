#ifndef POLYGLUE_DART_WAITER_HPP
#define POLYGLUE_DART_WAITER_HPP

#include <polyglue/abi.h>

#include <condition_variable>
#include <mutex>

namespace polyglue::dart {

// Holds a native thread until the isolate has run the call it queued, then hands it the status the isolate reported. A thread that runs an isolate of its own also wakes for the calls queued to that isolate, which only it can run.
class Waiter {
   public:
    void signal(Status status) noexcept {
        // The caller owns the waiter and destroys it as soon as it sees the result, so the notification ends before the lock opens.
        const std::lock_guard lock(storedMutex);
        storedStatus = status;
        storedDone = true;
        storedCondition.notify_one();
    }

    // Wakes the thread to run the calls queued to its own isolate.
    void wake() noexcept {
        const std::lock_guard lock(storedMutex);
        storedAwake = true;
        storedCondition.notify_one();
    }

    // Waits for the result, or for a wake-up, and returns whether the result is there.
    bool rest() noexcept {
        std::unique_lock lock(storedMutex);
        storedCondition.wait(lock, [this] { return storedDone || storedAwake; });
        storedAwake = false;
        return storedDone;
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
    bool storedAwake = false;
    Status storedStatus = Status::Ok;
};

}  // namespace polyglue::dart

#endif
