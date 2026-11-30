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
    Stream(std::shared_ptr<Context> context, std::uint32_t capacity) noexcept : context_(std::move(context)), capacity_(capacity) {
        context_->live_streams.fetch_add(1, std::memory_order_relaxed);
    }

    ~Stream() {
        release(queue_);
        context_->retire(context_->live_streams);
    }

    Stream(const Stream&) = delete;
    Stream& operator=(const Stream&) = delete;

    const std::shared_ptr<Context>& context() const noexcept { return context_; }

    pg_status subscribe() {
        const std::lock_guard lock(mutex_);

        if (subscribed_ || cancelled_) {
            return PG_INVALID_STATE;
        }

        subscribed_ = true;
        return PG_OK;
    }

    pg_status request(std::uint64_t count) {
        Notification ready;

        {
            const std::lock_guard lock(mutex_);

            if (cancelled_ || delivered_) {
                return PG_INVALID_STATE;
            }

            if (demand_ > UINT64_MAX - count) {
                return PG_INVALID_ARGUMENT;
            }

            demand_ += count;
            ready.swap(producer_ready_);
        }

        ready.dispatch();
        return PG_OK;
    }

    pg_status offer(pg_async_payload& item) {
        Notification ready;

        {
            const std::lock_guard lock(mutex_);

            if (cancelled_) {
                return PG_CANCELLED;
            }

            if (ended_) {
                return PG_INVALID_STATE;
            }

            if (!subscribed_ || demand_ == 0 || queue_.size() >= capacity_) {
                return PG_NOT_READY;
            }

            queue_.push_back(std::exchange(item, {}));
            --demand_;
            ready.swap(consumer_ready_);
        }

        ready.dispatch();
        return PG_OK;
    }

    pg_status end(pg_status status) {
        Notification ready;
        std::deque<pg_async_payload> released;

        {
            const std::lock_guard lock(mutex_);

            if (cancelled_) {
                return PG_CANCELLED;
            }

            if (ended_) {
                return PG_INVALID_STATE;
            }

            ended_ = true;
            terminal_ = status;
            demand_ = 0;

            // A failure releases the items the consumer has not taken, so its error is delivered next.
            if (status != PG_OK) {
                released.swap(queue_);
            }

            ready.swap(consumer_ready_);
        }

        release(released);
        ready.dispatch();
        return PG_OK;
    }

    pg_status take(pg_stream_event& event) {
        Notification ready;
        pg_status status = PG_OK;

        {
            const std::lock_guard lock(mutex_);

            if (cancelled_) {
                return PG_CANCELLED;
            }

            if (!queue_.empty()) {
                event = {PG_STREAM_ITEM, PG_OK, queue_.front()};
                queue_.pop_front();
                ready.swap(producer_ready_);
            } else if (ended_ && !delivered_) {
                delivered_ = true;
                event = {PG_STREAM_END, terminal_, {}};
            } else {
                status = delivered_ ? PG_INVALID_STATE : PG_NOT_READY;
            }
        }

        ready.dispatch();
        return status;
    }

    pg_status cancel() {
        Notification ready;
        Notification dropped;
        std::deque<pg_async_payload> released;

        {
            const std::lock_guard lock(mutex_);

            if (cancelled_ || delivered_) {
                return PG_INVALID_STATE;
            }

            cancelled_ = true;
            demand_ = 0;
            released.swap(queue_);
            dropped.swap(consumer_ready_);
            ready.swap(producer_ready_);
        }

        release(released);
        ready.dispatch();
        return PG_OK;
    }

    // A watch fires once. It fires at once when progress is already possible, otherwise on the next change.
    pg_status watch_consumer(pg_notification& notification) { return watch(notification, consumer_ready_, [this] { return cancelled_ || !queue_.empty() || (ended_ && !delivered_); }); }

    pg_status watch_producer(pg_notification& notification) { return watch(notification, producer_ready_, [this] { return cancelled_ || (subscribed_ && demand_ > 0 && queue_.size() < capacity_); }); }

    void abandon_unclaimed() {
        Notification ready;

        {
            const std::lock_guard lock(mutex_);

            if (subscribed_ || cancelled_) {
                return;
            }

            cancelled_ = true;
            ready.swap(producer_ready_);
        }

        ready.dispatch();
    }

   private:
    template <typename Ready>
    pg_status watch(pg_notification& notification, Notification& slot, Ready ready_now) {
        Notification fire;

        {
            const std::lock_guard lock(mutex_);

            if (slot.armed()) {
                return PG_INVALID_STATE;
            }

            slot.accept(notification);

            if (ready_now()) {
                fire.swap(slot);
            }
        }

        fire.dispatch();
        return PG_OK;
    }

    static void release(std::deque<pg_async_payload>& items) noexcept {
        for (auto& item : items) {
            if (item.destroy != nullptr) {
                item.destroy(item.data);
            }
        }

        items.clear();
    }

    std::shared_ptr<Context> context_;
    std::mutex mutex_;
    std::deque<pg_async_payload> queue_;
    const std::uint32_t capacity_;
    std::uint64_t demand_ = 0;
    bool subscribed_ = false;
    bool ended_ = false;
    bool cancelled_ = false;
    bool delivered_ = false;
    pg_status terminal_ = PG_OK;
    Notification consumer_ready_;
    Notification producer_ready_;
};

}  // namespace polyglue

#endif
