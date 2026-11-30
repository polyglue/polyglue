#ifndef POLYGLUE_STREAM_HPP
#define POLYGLUE_STREAM_HPP

#include <polyglue/stream.h>

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "context.hpp"
#include "notification.hpp"

namespace polyglue {

// One stream holds the bounded queue, the demand credits and the terminal state shared by its producer,
// source and subscription tickets. Every foreign callback runs after the stream lock is released.
class Stream {
   public:
    Stream(std::shared_ptr<Context> context, std::uint32_t capacity) noexcept : storedContext(std::move(context)), storedCapacity(capacity) {
        storedContext->liveStreams.fetch_add(1, std::memory_order_relaxed);
    }

    ~Stream() {
        release(storedQueue);
        storedContext->retire(storedContext->liveStreams);
    }

    Stream(const Stream&) = delete;
    Stream& operator=(const Stream&) = delete;

    const std::shared_ptr<Context>& context() const noexcept { return storedContext; }

    polyglue_status subscribe() {
        const std::lock_guard lock(storedMutex);

        if (subscribed || storedCancelled) {
            return POLYGLUE_INVALID_STATE;
        }

        subscribed = true;
        return POLYGLUE_OK;
    }

    polyglue_status request(std::uint64_t count) {
        Notification ready;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled || storedDelivered) {
                return POLYGLUE_INVALID_STATE;
            }

            if (storedDemand > UINT64_MAX - count) {
                return POLYGLUE_INVALID_ARGUMENT;
            }

            storedDemand += count;
            ready.swap(producerReady);
        }

        ready.dispatch();
        return POLYGLUE_OK;
    }

    polyglue_status offer(polyglue_async_payload& item) {
        Notification ready;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled) {
                return POLYGLUE_CANCELLED;
            }

            if (ended) {
                return POLYGLUE_INVALID_STATE;
            }

            if (!subscribed || storedDemand == 0 || storedQueue.size() >= storedCapacity) {
                return POLYGLUE_NOT_READY;
            }

            storedQueue.push_back(std::exchange(item, {}));
            --storedDemand;
            ready.swap(consumerReady);
        }

        ready.dispatch();
        return POLYGLUE_OK;
    }

    polyglue_status end(polyglue_status status) {
        Notification ready;
        std::deque<polyglue_async_payload> released;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled) {
                return POLYGLUE_CANCELLED;
            }

            if (ended) {
                return POLYGLUE_INVALID_STATE;
            }

            ended = true;
            storedTerminal = status;
            storedDemand = 0;

            // A failure releases the items the consumer has not taken, so its error is delivered next.
            if (status != POLYGLUE_OK) {
                released.swap(storedQueue);
            }

            ready.swap(consumerReady);
        }

        release(released);
        ready.dispatch();
        return POLYGLUE_OK;
    }

    polyglue_status take(polyglue_stream_event& event) {
        Notification ready;
        polyglue_status status = POLYGLUE_OK;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled) {
                return POLYGLUE_CANCELLED;
            }

            if (!storedQueue.empty()) {
                event = {POLYGLUE_STREAM_ITEM, POLYGLUE_OK, storedQueue.front()};
                storedQueue.pop_front();
                ready.swap(producerReady);
            } else if (ended && !storedDelivered) {
                storedDelivered = true;
                event = {POLYGLUE_STREAM_END, storedTerminal, {}};
            } else {
                status = storedDelivered ? POLYGLUE_INVALID_STATE : POLYGLUE_NOT_READY;
            }
        }

        ready.dispatch();
        return status;
    }

    polyglue_status cancel() {
        Notification ready;
        Notification dropped;
        std::deque<polyglue_async_payload> released;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled || storedDelivered) {
                return POLYGLUE_INVALID_STATE;
            }

            storedCancelled = true;
            storedDemand = 0;
            released.swap(storedQueue);
            dropped.swap(consumerReady);
            ready.swap(producerReady);
        }

        release(released);
        ready.dispatch();
        return POLYGLUE_OK;
    }

    // A watch fires once. It fires at once when progress is already possible, otherwise on the next change.
    polyglue_status watchConsumer(polyglue_notification& notification) {
        return watch(notification, consumerReady, [this] { return storedCancelled || !storedQueue.empty() || (ended && !storedDelivered); });
    }

    polyglue_status watchProducer(polyglue_notification& notification) {
        return watch(notification, producerReady, [this] { return storedCancelled || (subscribed && storedDemand > 0 && storedQueue.size() < storedCapacity); });
    }

    void abandonUnclaimed() {
        Notification ready;

        {
            const std::lock_guard lock(storedMutex);

            if (subscribed || storedCancelled) {
                return;
            }

            storedCancelled = true;
            ready.swap(producerReady);
        }

        ready.dispatch();
    }

   private:
    template <typename Ready>
    polyglue_status watch(polyglue_notification& notification, Notification& slot, Ready readyNow) {
        Notification fire;

        {
            const std::lock_guard lock(storedMutex);

            if (slot.armed()) {
                return POLYGLUE_INVALID_STATE;
            }

            slot.accept(notification);

            if (readyNow()) {
                fire.swap(slot);
            }
        }

        fire.dispatch();
        return POLYGLUE_OK;
    }

    static void release(std::deque<polyglue_async_payload>& items) noexcept {
        for (auto& item : items) {
            if (item.destroy != nullptr) {
                item.destroy(item.data);
            }
        }

        items.clear();
    }

    std::shared_ptr<Context> storedContext;
    std::mutex storedMutex;
    std::deque<polyglue_async_payload> storedQueue;
    const std::uint32_t storedCapacity;
    std::uint64_t storedDemand = 0;
    bool subscribed = false;
    bool ended = false;
    bool storedCancelled = false;
    bool storedDelivered = false;
    polyglue_status storedTerminal = POLYGLUE_OK;
    Notification consumerReady;
    Notification producerReady;
};

}  // namespace polyglue

#endif
