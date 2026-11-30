#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::create_cancellation(polyglue_token control, polyglue_token& source) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    const auto status = find_admission(control, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto ticket = issue(control.context, TicketKind::cancel_source);

    if (ticket.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    auto state = std::make_shared<CancellationState>(context);
    cancellation_tickets.emplace(ticket.ticket, CancellationTicket{ticket.context, std::move(state), nullptr});
    source = ticket;
    return POLYGLUE_OK;
}

polyglue_status Runtime::retain_cancellation(polyglue_token owner, TicketKind kind, polyglue_token& token) {
    const std::lock_guard lock(stored_mutex);
    const CancellationTicket* entry = nullptr;
    const auto status = find_cancellation(owner, kind, entry);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (entry->state->context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto ticket = issue(owner.context, TicketKind::cancel_token);

    if (ticket.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    cancellation_tickets.emplace(ticket.ticket, CancellationTicket{ticket.context, entry->state, nullptr});
    token = ticket;
    return POLYGLUE_OK;
}

polyglue_status Runtime::cancellation_requested(polyglue_token token, std::uint8_t& requested) {
    const std::lock_guard lock(stored_mutex);
    const CancellationTicket* entry = nullptr;
    const auto status = find_cancellation(token, TicketKind::cancel_token, entry);

    if (status == POLYGLUE_OK) {
        requested = entry->state->requested;
    }

    return status;
}

polyglue_status Runtime::subscribe_cancellation(polyglue_token token, polyglue_notification& notification, polyglue_token& observer) {
    std::shared_ptr<CancellationState> state;
    std::shared_ptr<CancellationObserver> registered;
    std::unique_lock lock(stored_mutex);
    const CancellationTicket* entry = nullptr;
    const auto status = find_cancellation(token, TicketKind::cancel_token, entry);

    if (status != POLYGLUE_OK) {
        return status;
    }

    state = entry->state;

    if (state->context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto ticket = issue(token.context, TicketKind::cancel_observer);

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
        cancellation_tickets.emplace(ticket.ticket, CancellationTicket{ticket.context, state, registered});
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
        dispatch_cancellation(*registered);
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::request_cancellation(polyglue_token source) {
    std::shared_ptr<CancellationState> state;

    {
        const std::lock_guard lock(stored_mutex);
        const CancellationTicket* entry = nullptr;
        const auto status = find_cancellation(source, TicketKind::cancel_source, entry);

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
            const std::lock_guard lock(stored_mutex);

            if (state->context->closing || state->pending.empty()) {
                return POLYGLUE_OK;
            }

            observer = std::move(state->pending.front());
            state->pending.pop_front();
            observer->queued = false;
            operation = observer->operation.lock();

            if (operation) {
                operation->settle(POLYGLUE_CANCELLED);
                discard_unclaimed(*operation, discarded);
                operation->notification.swap(ready);
            } else {
                observer->dispatching = true;
            }
        }

        if (operation) {
            ready.dispatch();
        } else {
            dispatch_cancellation(*observer);
        }
    }
}

void Runtime::dispatch_cancellation(CancellationObserver& observer) {
    observer.notification.dispatch();
    observer.notification.reset();

    const std::lock_guard lock(stored_mutex);
    observer.dispatching = false;
}

polyglue_status Runtime::release_cancellation(polyglue_token token, TicketKind kind) {
    std::shared_ptr<CancellationState> state;
    Notification discarded;
    const std::lock_guard lock(stored_mutex);
    const CancellationTicket* entry = nullptr;
    const auto status = find_cancellation(token, kind, entry);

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

    cancellation_tickets.erase(token.ticket);
    return POLYGLUE_OK;
}

polyglue_status Runtime::find_cancellation(polyglue_token token, TicketKind kind, const CancellationTicket*& ticket) const {
    const auto status = check(token, kind);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = cancellation_tickets.find(token.ticket);

    if (entry == cancellation_tickets.end() || entry->second.context != token.context) {
        return POLYGLUE_STALE_HANDLE;
    }

    ticket = &entry->second;
    return POLYGLUE_OK;
}

}  // namespace polyglue
