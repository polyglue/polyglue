#ifndef SUBSCRIPTIONS_CPP_LEVEL_SUBSCRIPTION_HPP
#define SUBSCRIPTIONS_CPP_LEVEL_SUBSCRIPTION_HPP

#include <memory>
#include <mutex>
#include <subscriptions/LevelListener.hpp>
#include <subscriptions/LevelSubscription.hpp>
#include <utility>

namespace app::subscriptions {

// Holds the listener of one subscription until it is cancelled or its feed closes. The feed asks for the listener again right before each delivery.
class CppLevelSubscription final : public LevelSubscription {
   public:
    explicit CppLevelSubscription(std::shared_ptr<LevelListener> listener) : storedListener(std::move(listener)) {}

    void cancel(polyglue::Completion<void> completion) override {
        end();
        (void)completion.complete();
    }

    // No copy of the listener is made here, because dropping the last one runs code of the app and the feed asks while it holds its own lock.
    bool active() override {
        const std::lock_guard lock(storedMutex);
        return storedListener != nullptr;
    }

    std::shared_ptr<LevelListener> listener() {
        const std::lock_guard lock(storedMutex);
        return storedListener;
    }

    // The listener is released outside the lock, because releasing it can run code of the app.
    void end() {
        std::shared_ptr<LevelListener> released;

        {
            const std::lock_guard lock(storedMutex);
            released = std::exchange(storedListener, nullptr);
        }
    }

   private:
    std::mutex storedMutex;
    std::shared_ptr<LevelListener> storedListener;
};

}  // namespace app::subscriptions

#endif
