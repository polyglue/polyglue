#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::createCancellation(polyglue_token control, polyglue_token& source) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const auto status = findAdmission(control, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto ticket = issue(control.context, TicketKind::cancelSource);

    if (ticket.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    auto state = std::make_shared<CancellationState>(context);
    cancellationTickets.emplace(ticket.ticket, CancellationTicket{ticket.context, std::move(state), nullptr});
    source = ticket;
    return POLYGLUE_OK;
}

polyglue_status Runtime::retainCancellation(polyglue_token owner, TicketKind kind, polyglue_token& token) {
    const std::lock_guard lock(storedMutex);
    const CancellationTicket* entry = nullptr;
    const auto status = findCancellation(owner, kind, entry);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (entry->state->context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto ticket = issue(owner.context, TicketKind::cancelToken);

    if (ticket.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    cancellationTickets.emplace(ticket.ticket, CancellationTicket{ticket.context, entry->state, nullptr});
    token = ticket;
    return POLYGLUE_OK;
}

polyglue_status Runtime::cancellationRequested(polyglue_token token, std::uint8_t& requested) {
    const std::lock_guard lock(storedMutex);
    const CancellationTicket* entry = nullptr;
    const auto status = findCancellation(token, TicketKind::cancelToken, entry);

    if (status == POLYGLUE_OK) {
        requested = entry->state->requested;
    }

    return status;
}

polyglue_status Runtime::subscribeCancellation(polyglue_token token, polyglue_notification& notification, polyglue_token& observer) {
    std::shared_ptr<CancellationState> state;
    std::shared_ptr<CancellationObserver> registered;
    std::unique_lock lock(storedMutex);
    const CancellationTicket* entry = nullptr;
    const auto status = findCancellation(token, TicketKind::cancelToken, entry);

    if (status != POLYGLUE_OK) {
        return status;
    }

    state = entry->state;

    if (state->context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto ticket = issue(token.context, TicketKind::cancelObserver);

    if (ticket.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    registered = std::make_shared<CancellationObserver>();
    const bool requested = state->requested;

    if (!requested) {
        registered->position = state->pending.insert(state->pending.end(), registered);
        registered->queued = true;
    }

    try {
        cancellationTickets.emplace(ticket.ticket, CancellationTicket{ticket.context, state, registered});
    } catch (...) {
        if (registered->queued) {
            state->pending.erase(registered->position);
        }

        throw;
    }

    registered->notification.accept(notification);
    registered->dispatching = requested;
    observer = ticket;
    lock.unlock();

    if (requested) {
        dispatchCancellation(*registered);
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::requestCancellation(polyglue_token source) {
    std::shared_ptr<CancellationState> state;

    {
        const std::lock_guard lock(storedMutex);
        const CancellationTicket* entry = nullptr;
        const auto status = findCancellation(source, TicketKind::cancelSource, entry);

        if (status != POLYGLUE_OK) {
            return status;
        }

        state = entry->state;

        if (state->context->closing) {
            return POLYGLUE_CLOSED_CONTEXT;
        }

        if (state->requested) {
            return POLYGLUE_OK;
        }

        state->requested = true;
    }

    for (;;) {
        std::shared_ptr<CancellationObserver> observer;
        std::shared_ptr<AsyncOperation> operation;
        AsyncPayload discarded;
        Notification ready;

        {
            const std::lock_guard lock(storedMutex);

            if (state->context->closing || state->pending.empty()) {
                return POLYGLUE_OK;
            }

            observer = std::move(state->pending.front());
            state->pending.pop_front();
            observer->queued = false;
            operation = observer->operation.lock();

            if (operation) {
                operation->settle(POLYGLUE_CANCELLED);
                discardUnclaimed(*operation, discarded);
                operation->notification.swap(ready);
            } else {
                observer->dispatching = true;
            }
        }

        if (operation) {
            ready.dispatch();
        } else {
            dispatchCancellation(*observer);
        }
    }
}

void Runtime::dispatchCancellation(CancellationObserver& observer) {
    observer.notification.dispatch();
    observer.notification.reset();

    const std::lock_guard lock(storedMutex);
    observer.dispatching = false;
}

polyglue_status Runtime::releaseCancellation(polyglue_token token, TicketKind kind) {
    std::shared_ptr<CancellationState> state;
    Notification discarded;
    const std::lock_guard lock(storedMutex);
    const CancellationTicket* entry = nullptr;
    const auto status = findCancellation(token, kind, entry);

    if (status != POLYGLUE_OK) {
        return status;
    }

    state = entry->state;

    if (entry->observer) {
        auto& observer = *entry->observer;

        if (observer.dispatching) {
            return POLYGLUE_DRAIN_PENDING;
        }

        if (observer.queued) {
            state->pending.erase(observer.position);
        }

        observer.notification.swap(discarded);
    }

    cancellationTickets.erase(token.ticket);
    return POLYGLUE_OK;
}

polyglue_status Runtime::findCancellation(polyglue_token token, TicketKind kind, const CancellationTicket*& ticket) const {
    const auto status = check(token, kind);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = cancellationTickets.find(token.ticket);

    if (entry == cancellationTickets.end() || entry->second.context != token.context) {
        return POLYGLUE_STALE_HANDLE;
    }

    ticket = &entry->second;
    return POLYGLUE_OK;
}

}  // namespace polyglue
