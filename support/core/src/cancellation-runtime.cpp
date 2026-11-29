#include "runtime.hpp"

namespace polyglue {

pg_status Runtime::create_cancellation(pg_token control, pg_token& source) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Context> context;
    const auto status = find_context(control, context);

    if (status != PG_OK) {
        return status;
    }

    if (context->closing) {
        return PG_CLOSED_CONTEXT;
    }

    const auto ticket = issue(control.context, TicketKind::cancel_source);

    if (ticket.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    auto state = std::make_shared<CancellationState>(context);
    cancellation_tickets_.emplace(ticket.ticket, CancellationTicket{ticket.context, std::move(state), nullptr});
    source = ticket;
    return PG_OK;
}

pg_status Runtime::retain_cancellation(pg_token owner, TicketKind kind, pg_token& token) {
    const std::lock_guard lock(mutex_);
    const CancellationTicket* entry = nullptr;
    const auto status = find_cancellation(owner, kind, entry);

    if (status != PG_OK) {
        return status;
    }

    if (entry->state->context->closing) {
        return PG_CLOSED_CONTEXT;
    }

    const auto ticket = issue(owner.context, TicketKind::cancel_token);

    if (ticket.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    cancellation_tickets_.emplace(ticket.ticket, CancellationTicket{ticket.context, entry->state, nullptr});
    token = ticket;
    return PG_OK;
}

pg_status Runtime::cancellation_requested(pg_token token, std::uint8_t& requested) {
    const std::lock_guard lock(mutex_);
    const CancellationTicket* entry = nullptr;
    const auto status = find_cancellation(token, TicketKind::cancel_token, entry);

    if (status == PG_OK) {
        requested = entry->state->requested;
    }

    return status;
}

pg_status Runtime::subscribe_cancellation(pg_token token, pg_notification& notification, pg_token& observer) {
    std::shared_ptr<CancellationState> state;
    std::shared_ptr<CancellationObserver> registered;
    std::unique_lock lock(mutex_);
    const CancellationTicket* entry = nullptr;
    const auto status = find_cancellation(token, TicketKind::cancel_token, entry);

    if (status != PG_OK) {
        return status;
    }

    state = entry->state;

    if (state->context->closing) {
        return PG_CLOSED_CONTEXT;
    }

    const auto ticket = issue(token.context, TicketKind::cancel_observer);

    if (ticket.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    registered = std::make_shared<CancellationObserver>();
    const bool requested = state->requested;

    if (!requested) {
        registered->position = state->pending.insert(state->pending.end(), registered);
        registered->queued = true;
    }

    try {
        cancellation_tickets_.emplace(ticket.ticket, CancellationTicket{ticket.context, state, registered});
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

    return PG_OK;
}

pg_status Runtime::request_cancellation(pg_token source) {
    std::shared_ptr<CancellationState> state;

    {
        const std::lock_guard lock(mutex_);
        const CancellationTicket* entry = nullptr;
        const auto status = find_cancellation(source, TicketKind::cancel_source, entry);

        if (status != PG_OK) {
            return status;
        }

        state = entry->state;

        if (state->context->closing) {
            return PG_CLOSED_CONTEXT;
        }

        if (state->requested) {
            return PG_OK;
        }

        state->requested = true;
    }

    for (;;) {
        std::shared_ptr<CancellationObserver> observer;
        std::shared_ptr<AsyncOperation> operation;
        AsyncPayload discarded;
        Notification ready;

        {
            const std::lock_guard lock(mutex_);

            if (state->context->closing || state->pending.empty()) {
                return PG_OK;
            }

            observer = std::move(state->pending.front());
            state->pending.pop_front();
            observer->queued = false;
            operation = observer->operation.lock();

            if (operation) {
                operation->settle(PG_CANCELLED);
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

    const std::lock_guard lock(mutex_);
    observer.dispatching = false;
}

pg_status Runtime::release_cancellation(pg_token token, TicketKind kind) {
    std::shared_ptr<CancellationState> state;
    Notification discarded;
    const std::lock_guard lock(mutex_);
    const CancellationTicket* entry = nullptr;
    const auto status = find_cancellation(token, kind, entry);

    if (status != PG_OK) {
        return status;
    }

    state = entry->state;

    if (entry->observer) {
        auto& observer = *entry->observer;

        if (observer.dispatching) {
            return PG_DRAIN_PENDING;
        }

        if (observer.queued) {
            state->pending.erase(observer.position);
        }

        observer.notification.swap(discarded);
    }

    cancellation_tickets_.erase(token.ticket);
    return PG_OK;
}

pg_status Runtime::find_cancellation(pg_token token, TicketKind kind, const CancellationTicket*& ticket) const {
    const auto status = check(token, kind);

    if (status != PG_OK) {
        return status;
    }

    const auto entry = cancellation_tickets_.find(token.ticket);

    if (entry == cancellation_tickets_.end() || entry->second.context != token.context) {
        return PG_STALE_HANDLE;
    }

    ticket = &entry->second;
    return PG_OK;
}

}  // namespace polyglue
