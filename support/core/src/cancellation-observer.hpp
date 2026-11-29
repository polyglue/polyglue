#ifndef POLYGLUE_CANCELLATION_OBSERVER_HPP
#define POLYGLUE_CANCELLATION_OBSERVER_HPP

#include <list>
#include <memory>

#include "notification.hpp"

namespace polyglue {

class AsyncOperation;

struct CancellationObserver {
    using Queue = std::list<std::shared_ptr<CancellationObserver>>;

    Notification notification;
    std::weak_ptr<AsyncOperation> operation;
    Queue::iterator position;
    bool queued = false;
    bool dispatching = false;
};

}  // namespace polyglue

#endif
