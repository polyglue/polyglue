#ifndef POLYGLUE_SERVICE_OBSERVER_HPP
#define POLYGLUE_SERVICE_OBSERVER_HPP

#include <atomic>
#include <memory>
#include <utility>

#include "attachment.hpp"
#include "notification.hpp"

namespace polyglue {

// The runtime lock guards every state change. Signals for one observer never overlap, and a signal requested while one runs is delivered once afterwards.
class ServiceObserver {
   public:
    explicit ServiceObserver(std::shared_ptr<Attachment> host) noexcept : storedHost(std::move(host)) {}

    ServiceObserver(const ServiceObserver&) = delete;
    ServiceObserver& operator=(const ServiceObserver&) = delete;

    void accept(abi::Notification& notification) noexcept { storedNotification.accept(notification); }

    const Attachment* host() const noexcept { return storedHost.get(); }

    bool closed() const noexcept { return storedClosed; }

    bool begin() noexcept {
        if (storedClosed) {
            return false;
        }

        if (storedRunning) {
            storedPending = true;
            return false;
        }

        storedRunning = true;

        if (storedHost) {
            storedHost->notifications.fetch_add(1, std::memory_order_relaxed);
        }

        return true;
    }

    void dispatch() const noexcept { storedNotification.dispatch(); }

    // Lets the host drain once its signal returned and a closed observer released its notification. The caller holds no lock.
    void leave() const noexcept {
        if (storedHost) {
            storedHost->context->retire(storedHost->notifications);
        }
    }

    // Returns true when another signal arrived during the dispatch. A closed observer hands its notification over for destruction outside the lock.
    bool finish(Notification& released) noexcept {
        if (!storedClosed && storedPending) {
            storedPending = false;
            return true;
        }

        storedRunning = false;
        storedPending = false;

        if (storedClosed) {
            released.swap(storedNotification);
        }

        return false;
    }

    // A running signal keeps the notification, and its dispatcher releases it when the signal returns.
    void close(Notification& released) noexcept {
        storedClosed = true;

        if (!storedRunning) {
            released.swap(storedNotification);
        }
    }

   private:
    const std::shared_ptr<Attachment> storedHost;
    Notification storedNotification;
    bool storedRunning = false;
    bool storedPending = false;
    bool storedClosed = false;
};

}  // namespace polyglue

#endif
