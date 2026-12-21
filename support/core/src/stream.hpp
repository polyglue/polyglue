#ifndef POLYGLUE_STREAM_HPP
#define POLYGLUE_STREAM_HPP

#include <polyglue/stream.h>

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <polyglue/status.hpp>
#include <utility>
#include <vector>

#include "context.hpp"
#include "notification.hpp"

namespace polyglue {

// One stream holds the bounded queue, the demand credits and the terminal state shared by its producer,
// source and subscription tickets. Every foreign callback runs after the stream lock is released.
class Stream {
   public:
    // The constructor may throw, because libstdc++ allocates while it default-constructs the queue. The runtime builds a stream where an allocation failure becomes RESOURCE_EXHAUSTED.
    Stream(std::shared_ptr<Context> context, std::uint32_t capacity) : storedContext(std::move(context)), storedCapacity(capacity) {
        storedCounted = storedContext->reserve(ContextCounter::streams);
    }

    ~Stream() {
        release(storedQueue);
        release(storedFailure);

        if (storedCounted) {
            storedContext->retire(storedContext->liveStreams);
        }
    }

    Stream(const Stream&) = delete;
    Stream& operator=(const Stream&) = delete;

    const std::shared_ptr<Context>& context() const noexcept { return storedContext; }

    Status subscribe() {
        const std::lock_guard lock(storedMutex);

        if (subscribed || storedCancelled) {
            return Status::InvalidState;
        }

        subscribed = true;
        return Status::Ok;
    }

    Status request(std::uint64_t count) {
        Notification ready;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled || storedDelivered) {
                return Status::InvalidState;
            }

            if (storedDemand > UINT64_MAX - count) {
                return Status::InvalidArgument;
            }

            storedDemand += count;
            ready.swap(producerReady);
        }

        ready.dispatch();
        return Status::Ok;
    }

    Status offer(abi::AsyncPayload& item) {
        Notification ready;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled) {
                return Status::Cancelled;
            }

            if (ended) {
                return Status::InvalidState;
            }

            if (!subscribed || storedDemand == 0 || storedQueue.size() >= storedCapacity) {
                return Status::NotReady;
            }

            storedQueue.push_back(std::exchange(item, {}));
            --storedDemand;
            ready.swap(consumerReady);
        }

        ready.dispatch();
        return Status::Ok;
    }

    // A failure may carry the producer's error details, which the end event hands to the consumer. The stream takes them only when the end is accepted.
    Status end(Status status, abi::AsyncPayload& failure) {
        Notification ready;
        std::deque<abi::AsyncPayload> released;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled) {
                return Status::Cancelled;
            }

            if (ended) {
                return Status::InvalidState;
            }

            ended = true;
            storedTerminal = status;
            storedFailure = std::exchange(failure, {});
            storedDemand = 0;

            // A failure releases the items the consumer has not taken, so its error is delivered next.
            if (status != Status::Ok) {
                released.swap(storedQueue);
            }

            ready.swap(consumerReady);
        }

        release(released);
        ready.dispatch();
        return Status::Ok;
    }

    Status take(abi::StreamEvent& event) {
        Notification ready;
        Status status = Status::Ok;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled) {
                return Status::Cancelled;
            }

            if (!storedQueue.empty()) {
                event = {abi::streamItem, Status::Ok, storedQueue.front()};
                storedQueue.pop_front();
                ready.swap(producerReady);
            } else if (ended && !storedDelivered) {
                storedDelivered = true;
                event = {abi::streamEnd, storedTerminal, std::exchange(storedFailure, {})};
            } else {
                status = storedDelivered ? Status::InvalidState : Status::NotReady;
            }
        }

        ready.dispatch();
        return status;
    }

    Status cancel() {
        Notification ready;
        Notification dropped;
        std::deque<abi::AsyncPayload> released;
        abi::AsyncPayload failure{};

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled || storedDelivered) {
                return Status::InvalidState;
            }

            storedCancelled = true;
            storedDemand = 0;
            released.swap(storedQueue);
            failure = std::exchange(storedFailure, {});
            dropped.swap(consumerReady);
            ready.swap(producerReady);
        }

        release(released);
        release(failure);
        ready.dispatch();
        return Status::Ok;
    }

    // A watch fires once. It fires at once when progress is already possible, otherwise on the next change.
    Status watchConsumer(abi::Notification& notification) {
        return watch(notification, consumerReady, [this] { return storedCancelled || !storedQueue.empty() || (ended && !storedDelivered); });
    }

    Status watchProducer(abi::Notification& notification) {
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

    bool counted() const noexcept { return storedCounted; }

   private:
    template <typename Ready>
    Status watch(abi::Notification& notification, Notification& slot, Ready readyNow) {
        Notification fire;

        {
            const std::lock_guard lock(storedMutex);

            if (slot.armed()) {
                return Status::InvalidState;
            }

            slot.accept(notification);

            if (readyNow()) {
                fire.swap(slot);
            }
        }

        fire.dispatch();
        return Status::Ok;
    }

    static void release(std::deque<abi::AsyncPayload>& items) noexcept {
        for (auto& item : items) {
            release(item);
        }

        items.clear();
    }

    static void release(abi::AsyncPayload& item) noexcept {
        if (item.destroy != nullptr) {
            item.destroy(item.data);
        }

        item = {};
    }

    std::shared_ptr<Context> storedContext;
    std::mutex storedMutex;
    std::deque<abi::AsyncPayload> storedQueue;
    const std::uint32_t storedCapacity;
    bool storedCounted = false;
    std::uint64_t storedDemand = 0;
    bool subscribed = false;
    bool ended = false;
    bool storedCancelled = false;
    bool storedDelivered = false;
    Status storedTerminal = Status::Ok;
    abi::AsyncPayload storedFailure{};
    Notification consumerReady;
    Notification producerReady;
};

}  // namespace polyglue

#endif
