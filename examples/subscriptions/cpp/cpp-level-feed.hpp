#ifndef SUBSCRIPTIONS_CPP_LEVEL_FEED_HPP
#define SUBSCRIPTIONS_CPP_LEVEL_FEED_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/task.hpp>
#include <string>
#include <subscriptions/LevelFeed.hpp>
#include <subscriptions/LevelListener.hpp>
#include <subscriptions/LevelSubscription.hpp>
#include <utility>
#include <vector>

#include "cpp-level-subscription.hpp"

namespace app::subscriptions {

// Delivers one level at a time. A coroutine waits for each listener without holding a thread, and no listener runs under the lock.
class CppLevelFeed final : public LevelFeed, public std::enable_shared_from_this<CppLevelFeed> {
   public:
    explicit CppLevelFeed(std::size_t capacity) : storedCapacity(capacity) {}

    void setListener(std::optional<std::shared_ptr<LevelListener>> listener, polyglue::Completion<void> completion) override {
        // The replaced listener is released outside the lock, because releasing it can run code of the app.
        std::shared_ptr<LevelListener> replaced;

        {
            const std::lock_guard lock(storedMutex);
            replaced = std::exchange(storedListener, listener.value_or(nullptr));
        }

        (void)completion.complete();
    }

    void subscribe(std::shared_ptr<LevelListener> listener, polyglue::Completion<std::shared_ptr<LevelSubscription>> completion) override {
        auto subscription = std::make_shared<CppLevelSubscription>(std::move(listener));

        {
            const std::lock_guard lock(storedMutex);
            std::erase_if(storedSubscriptions, [](const auto& item) { return !item->active(); });
            storedSubscriptions.push_back(subscription);
        }

        // Nobody could cancel a subscription that its caller never received.
        if (completion.complete(subscription) != polyglue::Status::Ok) {
            subscription->end();
        }
    }

    void publish(int32_t level, polyglue::Completion<int32_t> completion) override {
        bool idle = false;

        {
            const std::lock_guard lock(storedMutex);

            if (storedPending.size() < storedCapacity) {
                storedPending.push_back({level, std::move(completion)});
                idle = !std::exchange(storedDelivering, true);
            }
        }

        if (completion.valid()) {
            (void)completion.fail(polyglue::Status::ResourceExhausted, "Too many levels wait for their turn");
        }

        if (idle) {
            deliver(shared_from_this()).detach();
        }
    }

    void close(polyglue::Completion<void> completion) override {
        std::shared_ptr<LevelListener> replaced;
        std::vector<std::shared_ptr<CppLevelSubscription>> ended;
        std::deque<Pending> dropped;

        {
            const std::lock_guard lock(storedMutex);
            replaced = std::exchange(storedListener, nullptr);
            ended = std::exchange(storedSubscriptions, {});
            dropped = std::exchange(storedPending, {});
        }

        for (const auto& subscription : ended) {
            subscription->end();
        }

        for (const auto& pending : dropped) {
            (void)pending.completion.fail(polyglue::Status::Cancelled, "The feed closed before this level had its turn");
        }

        (void)completion.complete();
    }

   private:
    struct Pending {
        int32_t level;
        polyglue::Completion<int32_t> completion;
    };

    // Returns why the listener failed, or an empty text.
    // It has no loop, because Emscripten 7.0.1 miscompiles a try block that awaits inside a loop, see https://github.com/llvm/llvm-project/issues/226735.
    static polyglue::Task<std::string> offer(std::shared_ptr<LevelListener> listener, int32_t level) {
        try {
            co_await listener->receive(level);
        } catch (const polyglue::RuntimeError& error) {
            co_return error.what();
        }

        co_return "";
    }

    // Runs until no level waits. The feed stays alive while a listener answers, because the coroutine holds it.
    static polyglue::Task<> deliver(std::shared_ptr<CppLevelFeed> feed) {
        while (auto pending = feed->next()) {
            const auto subscriptions = feed->subscriptions();
            int32_t delivered = 0;
            std::string failure;

            for (std::size_t position = 0; position <= subscriptions.size(); ++position) {
                // The slot comes first. Each listener is read right before its delivery, so one that was replaced or cancelled meanwhile no longer receives the level.
                const auto listener = position == 0 ? feed->slotListener() : subscriptions[position - 1]->listener();

                if (!listener) {
                    continue;
                }

                auto refusal = co_await offer(listener, pending->level);

                if (refusal.empty()) {
                    ++delivered;
                } else {
                    failure = std::move(refusal);
                }
            }

            if (failure.empty()) {
                (void)pending->completion.complete(delivered);
            } else {
                (void)pending->completion.fail(polyglue::Status::ProviderFailed, "A listener failed: " + failure);
            }
        }
    }

    std::optional<Pending> next() {
        const std::lock_guard lock(storedMutex);

        if (storedPending.empty()) {
            storedDelivering = false;
            return std::nullopt;
        }

        std::optional<Pending> pending(std::move(storedPending.front()));
        storedPending.pop_front();
        return pending;
    }

    std::shared_ptr<LevelListener> slotListener() {
        const std::lock_guard lock(storedMutex);
        return storedListener;
    }

    std::vector<std::shared_ptr<CppLevelSubscription>> subscriptions() {
        const std::lock_guard lock(storedMutex);
        return storedSubscriptions;
    }

    const std::size_t storedCapacity;
    std::mutex storedMutex;
    std::shared_ptr<LevelListener> storedListener;
    std::vector<std::shared_ptr<CppLevelSubscription>> storedSubscriptions;
    std::deque<Pending> storedPending;
    bool storedDelivering = false;
};

}  // namespace app::subscriptions

#endif
