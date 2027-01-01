#ifndef POLYGLUE_STREAM_HPP
#define POLYGLUE_STREAM_HPP

#include <polyglue/bridge.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <polyglue/status.hpp>
#include <utility>
#include <vector>

#include "context.hpp"
#include "notification.hpp"
#include "resource-budget.hpp"
#include "stream-queue.hpp"
#include "value-sides.hpp"

namespace polyglue {

// One stream holds the bounded queue, the demand credits and the terminal state shared by its producer,
// source and subscription tickets. Every foreign callback runs after the stream lock is released.
class Stream {
   public:
    Stream(std::shared_ptr<Context> context, std::uint32_t capacity) : storedContext(std::move(context)), storedCapacity(capacity), storedBytes(storedContext->limits.limit(ContextBudget::streamQueuedBytes), &storedContext->queuedBytes) {
        storedCounted = storedContext->reserve(ContextCounter::streams);
    }

    ~Stream() {
        release(storedQueue);
        release(storedFailure);

        // Every watch already ran or was dropped, because a released side ends or cancels the stream and a watch of a stream that is over runs at once.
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

    Status offer(abi::Payload& item) {
        Notification ready;

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled) {
                return Status::Cancelled;
            }

            if (ended) {
                return Status::InvalidState;
            }

            // An item larger than the whole byte limit never fits, so waiting would not help its producer.
            if (!storedBytes.holds(item.size)) {
                return Status::ResourceExhausted;
            }

            if (!subscribed || storedDemand == 0 || storedQueue.size() >= storedCapacity) {
                return Status::NotReady;
            }

            // An item over the byte limit waits like one over the capacity, and the producer watch then waits for its size.
            if (!storedBytes.admits(item.size)) {
                storedRefused = item.size;
                return Status::NotReady;
            }

            storedQueue.prepare();

            if (!storedBytes.reserve(item.size)) {
                return Status::ResourceExhausted;
            }

            storedQueue.push(std::exchange(item, {}));
            storedRefused = 0;
            --storedDemand;
            ready.swap(consumerReady);
        }

        ready.dispatch();
        return Status::Ok;
    }

    // Answers an offer that no reader can take yet. A stream that is over says so, because its producer would wait for a reader forever.
    Status unread() {
        const std::lock_guard lock(storedMutex);

        if (storedCancelled) {
            return Status::Cancelled;
        }

        return ended ? Status::InvalidState : Status::NotReady;
    }

    // A failure may carry the producer's error details, which the end event hands to the consumer. The stream takes them only when the end is accepted.
    Status end(Status status, abi::Payload& failure) {
        Notification ready;
        Notification unread;
        Notification uncancelled;
        StreamQueue released;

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

            // The producer that ends the stream has nothing left to wait for, so its watches drop unrun.
            unread.swap(producerReady);
            uncancelled.swap(producerCancelled);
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
                event = {abi::streamItem, Status::Ok, storedQueue.pop()};
                storedBytes.release(event.item.size);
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

    // The reader stops the stream itself, so its own watch drops unrun and the producer learns at once.
    Status cancel() { return stop(false); }

    // The context closes. Nobody can continue the stream, so a watch of either side runs and finds it cancelled.
    void close() { (void)stop(true); }

    // A watch fires once. It fires at once when progress is already possible or the stream is over, because the next call then answers, otherwise on the next change.
    Status watchConsumer(abi::Notification& notification) {
        return watch(notification, consumerReady, [this] { return storedCancelled || ended || !storedQueue.empty(); });
    }

    Status watchProducer(abi::Notification& notification) {
        return watch(notification, producerReady, [this] { return storedCancelled || ended || (subscribed && storedDemand > 0 && storedQueue.size() < storedCapacity && storedBytes.admits(storedRefused)); });
    }

    // Tells the producer that nobody will read the stream, even while its consumer still has demand. It fires before the demand watch, so a producer woken by a cancellation already knows it. An ended stream has nothing left to stop.
    Status watchCancellation(abi::Notification& notification) {
        Notification fire;

        {
            const std::lock_guard lock(storedMutex);

            if (ended || producerCancelled.armed()) {
                return Status::InvalidState;
            }

            producerCancelled.accept(notification);

            if (storedCancelled) {
                fire.swap(producerCancelled);
            }
        }

        fire.dispatch();
        return Status::Ok;
    }

    void abandonUnclaimed() {
        Notification ready;
        Notification cancelled;

        {
            const std::lock_guard lock(storedMutex);

            if (subscribed || storedCancelled) {
                return;
            }

            storedCancelled = true;
            ready.swap(producerReady);
            cancelled.swap(producerCancelled);
        }

        cancelled.dispatch();
        ready.dispatch();
    }

    bool counted() const noexcept { return storedCounted; }

    // How the items cross, once a token left C++. The runtime lock guards it.
    ValueSides sides;

   private:
    Status stop(bool wakesConsumer) {
        Notification ready;
        Notification cancelled;
        Notification consumer;
        StreamQueue released;
        abi::Payload failure{};

        {
            const std::lock_guard lock(storedMutex);

            if (storedCancelled || storedDelivered) {
                return Status::InvalidState;
            }

            storedCancelled = true;
            storedDemand = 0;
            released.swap(storedQueue);
            failure = std::exchange(storedFailure, {});
            consumer.swap(consumerReady);
            ready.swap(producerReady);
            cancelled.swap(producerCancelled);
        }

        release(released);
        release(failure);
        cancelled.dispatch();
        ready.dispatch();

        if (wakesConsumer) {
            consumer.dispatch();
        }

        return Status::Ok;
    }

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

    void release(StreamQueue& items) noexcept {
        while (!items.empty()) {
            auto item = items.pop();
            const auto size = item.size;
            release(item);
            storedBytes.release(size);
        }
    }

    static void release(abi::Payload& item) noexcept {
        if (item.destroy != nullptr) {
            item.destroy(item.data);
        }

        item = {};
    }

    std::shared_ptr<Context> storedContext;
    std::mutex storedMutex;
    StreamQueue storedQueue;
    const std::uint32_t storedCapacity;
    bool storedCounted = false;
    // The bytes of the queued items, which are guarded by the stream lock except when dropped items return them.
    ResourceBudget storedBytes;
    std::uint64_t storedRefused = 0;
    std::uint64_t storedDemand = 0;
    bool subscribed = false;
    bool ended = false;
    bool storedCancelled = false;
    bool storedDelivered = false;
    Status storedTerminal = Status::Ok;
    abi::Payload storedFailure{};
    Notification consumerReady;
    Notification producerReady;
    Notification producerCancelled;
};

}  // namespace polyglue

#endif
