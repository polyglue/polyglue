#ifndef CONFORMANCE_PAIRS_HOST_THREAD_HPP
#define CONFORMANCE_PAIRS_HOST_THREAD_HPP

#include <condition_variable>
#include <mutex>
#include <optional>
#include <queue>
#include <thread>
#include <utility>

#include "host-action.hpp"

namespace conformance::pairs {

// The thread that runs the actions of the hosts, one after another. It ends with the process.
class HostThread {
   public:
    static HostThread& shared() {
        static HostThread thread;
        return thread;
    }

    HostThread(const HostThread&) = delete;
    HostThread& operator=(const HostThread&) = delete;

    ~HostThread() {
        {
            const std::lock_guard lock(storedMutex);
            storedEnded = true;
        }

        storedChanged.notify_one();
        storedThread.join();
    }

    void post(HostAction action) {
        {
            const std::lock_guard lock(storedMutex);
            storedActions.push(std::move(action));
        }

        storedChanged.notify_one();
    }

   private:
    // The thread starts last, because it uses every other member.
    HostThread() : storedThread([this] { work(); }) {}

    void work() {
        while (const auto action = take()) {
            action->run();
        }
    }

    std::optional<HostAction> take() {
        std::unique_lock lock(storedMutex);
        storedChanged.wait(lock, [this] { return storedEnded || !storedActions.empty(); });

        if (storedEnded) {
            return std::nullopt;
        }

        auto action = std::move(storedActions.front());
        storedActions.pop();
        return action;
    }

    std::mutex storedMutex;
    std::condition_variable storedChanged;
    std::queue<HostAction> storedActions;
    bool storedEnded = false;
    std::thread storedThread;
};

}  // namespace conformance::pairs

#endif
