#ifndef POLYGLUE_SERVICE_OBSERVER_HPP
#define POLYGLUE_SERVICE_OBSERVER_HPP

#include <memory>
#include <utility>

#include "attachment.hpp"
#include "notification.hpp"

namespace polyglue {

// The runtime lock guards every state change. Signals for one observer never overlap, and a signal requested while one runs is delivered once afterwards.
class ServiceObserver {
   public:
    explicit ServiceObserver(std::shared_ptr<Attachment> host) noexcept : stored_host(std::move(host)) {}

    ServiceObserver(const ServiceObserver&) = delete;
    ServiceObserver& operator=(const ServiceObserver&) = delete;

    void accept(polyglue_notification& notification) noexcept { stored_notification.accept(notification); }

    const Attachment* host() const noexcept { return stored_host.get(); }

    bool closed() const noexcept { return stored_closed; }

    bool begin() noexcept {
        if (stored_closed) {
            return false;
        }

        if (stored_running) {
            stored_pending = true;
            return false;
        }

        stored_running = true;
        return true;
    }

    void dispatch() const noexcept { stored_notification.dispatch(); }

    // Returns true when another signal arrived during the dispatch. A closed observer hands its notification over for destruction outside the lock.
    bool finish(Notification& released) noexcept {
        if (!stored_closed && stored_pending) {
            stored_pending = false;
            return true;
        }

        stored_running = false;
        stored_pending = false;

        if (stored_closed) {
            released.swap(stored_notification);
        }

        return false;
    }

    // A running signal keeps the notification, and its dispatcher releases it when the signal returns.
    void close(Notification& released) noexcept {
        stored_closed = true;

        if (!stored_running) {
            released.swap(stored_notification);
        }
    }

   private:
    std::shared_ptr<Attachment> stored_host;
    Notification stored_notification;
    bool stored_running = false;
    bool stored_pending = false;
    bool stored_closed = false;
};

}  // namespace polyglue

#endif
