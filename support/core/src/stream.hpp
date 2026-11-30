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
    Stream(std::shared_ptr<Context> context, std::uint32_t capacity) noexcept : stored_context(std::move(context)), stored_capacity(capacity) {
        stored_context->live_streams.fetch_add(1, std::memory_order_relaxed);
    }

    ~Stream() {
        release(stored_queue);
        stored_context->retire(stored_context->live_streams);
    }

    Stream(const Stream&) = delete;
    Stream& operator=(const Stream&) = delete;

    const std::shared_ptr<Context>& context() const noexcept { return stored_context; }

    polyglue_status subscribe() {
        const std::lock_guard lock(stored_mutex);

        if (subscribed || stored_cancelled) {
            return POLYGLUE_INVALID_STATE;
        }

        subscribed = true;
        return POLYGLUE_OK;
    }

    polyglue_status request(std::uint64_t count) {
        Notification ready;

        {
            const std::lock_guard lock(stored_mutex);

            if (stored_cancelled || stored_delivered) {
                return POLYGLUE_INVALID_STATE;
            }

            if (stored_demand > UINT64_MAX - count) {
                return POLYGLUE_INVALID_ARGUMENT;
            }

            stored_demand += count;
            ready.swap(producer_ready);
        }

        ready.dispatch();
        return POLYGLUE_OK;
    }

    polyglue_status offer(polyglue_async_payload& item) {
        Notification ready;

        {
            const std::lock_guard lock(stored_mutex);

            if (stored_cancelled) {
                return POLYGLUE_CANCELLED;
            }

            if (ended) {
                return POLYGLUE_INVALID_STATE;
            }

            if (!subscribed || stored_demand == 0 || stored_queue.size() >= stored_capacity) {
                return POLYGLUE_NOT_READY;
            }

            stored_queue.push_back(std::exchange(item, {}));
            --stored_demand;
            ready.swap(consumer_ready);
        }

        ready.dispatch();
        return POLYGLUE_OK;
    }

    polyglue_status end(polyglue_status status) {
        Notification ready;
        std::deque<polyglue_async_payload> released;

        {
            const std::lock_guard lock(stored_mutex);

            if (stored_cancelled) {
                return POLYGLUE_CANCELLED;
            }

            if (ended) {
                return POLYGLUE_INVALID_STATE;
            }

            ended = true;
            stored_terminal = status;
            stored_demand = 0;

            // A failure releases the items the consumer has not taken, so its error is delivered next.
            if (status != POLYGLUE_OK) {
                released.swap(stored_queue);
            }

            ready.swap(consumer_ready);
        }

        release(released);
        ready.dispatch();
        return POLYGLUE_OK;
    }

    polyglue_status take(polyglue_stream_event& event) {
        Notification ready;
        polyglue_status status = POLYGLUE_OK;

        {
            const std::lock_guard lock(stored_mutex);

            if (stored_cancelled) {
                return POLYGLUE_CANCELLED;
            }

            if (!stored_queue.empty()) {
                event = {POLYGLUE_STREAM_ITEM, POLYGLUE_OK, stored_queue.front()};
                stored_queue.pop_front();
                ready.swap(producer_ready);
            } else if (ended && !stored_delivered) {
                stored_delivered = true;
                event = {POLYGLUE_STREAM_END, stored_terminal, {}};
            } else {
                status = stored_delivered ? POLYGLUE_INVALID_STATE : POLYGLUE_NOT_READY;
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
            const std::lock_guard lock(stored_mutex);

            if (stored_cancelled || stored_delivered) {
                return POLYGLUE_INVALID_STATE;
            }

            stored_cancelled = true;
            stored_demand = 0;
            released.swap(stored_queue);
            dropped.swap(consumer_ready);
            ready.swap(producer_ready);
        }

        release(released);
        ready.dispatch();
        return POLYGLUE_OK;
    }

    // A watch fires once. It fires at once when progress is already possible, otherwise on the next change.
    polyglue_status watch_consumer(polyglue_notification& notification) { return watch(notification, consumer_ready, [this] { return stored_cancelled || !stored_queue.empty() || (ended && !stored_delivered); }); }

    polyglue_status watch_producer(polyglue_notification& notification) { return watch(notification, producer_ready, [this] { return stored_cancelled || (subscribed && stored_demand > 0 && stored_queue.size() < stored_capacity); }); }

    void abandon_unclaimed() {
        Notification ready;

        {
            const std::lock_guard lock(stored_mutex);

            if (subscribed || stored_cancelled) {
                return;
            }

            stored_cancelled = true;
            ready.swap(producer_ready);
        }

        ready.dispatch();
    }

   private:
    template <typename Ready>
    polyglue_status watch(polyglue_notification& notification, Notification& slot, Ready ready_now) {
        Notification fire;

        {
            const std::lock_guard lock(stored_mutex);

            if (slot.armed()) {
                return POLYGLUE_INVALID_STATE;
            }

            slot.accept(notification);

            if (ready_now()) {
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

    std::shared_ptr<Context> stored_context;
    std::mutex stored_mutex;
    std::deque<polyglue_async_payload> stored_queue;
    const std::uint32_t stored_capacity;
    std::uint64_t stored_demand = 0;
    bool subscribed = false;
    bool ended = false;
    bool stored_cancelled = false;
    bool stored_delivered = false;
    polyglue_status stored_terminal = POLYGLUE_OK;
    Notification consumer_ready;
    Notification producer_ready;
};

}  // namespace polyglue

#endif
