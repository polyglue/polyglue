#include "runtime.hpp"

namespace polyglue {

Status Runtime::createCancellation(detail::Token control, detail::Token& source) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const auto status = findAdmission(control, context);

    if (status != Status::Ok) {
        return status;
    }

    if (context->closing) {
        return Status::ClosedContext;
    }

    const auto ticket = issue(control.context, TicketKind::cancelSource);

    if (ticket.ticket == 0) {
        return Status::ResourceExhausted;
    }

    auto state = std::make_shared<CancellationState>(context);

    if (!state->counted) {
        return Status::ResourceExhausted;
    }

    cancellationTickets.emplace(ticket.ticket, CancellationTicket{ticket.context, std::move(state), nullptr});
    source = ticket;
    return Status::Ok;
}

Status Runtime::retainCancellation(detail::Token owner, TicketKind kind, detail::Token& token) {
    const std::lock_guard lock(storedMutex);
    const CancellationTicket* entry = nullptr;
    const auto status = findCancellation(owner, kind, entry);

    if (status != Status::Ok) {
        return status;
    }

    if (entry->state->context->closing) {
        return Status::ClosedContext;
    }

    const auto ticket = issue(owner.context, TicketKind::cancelToken);

    if (ticket.ticket == 0) {
        return Status::ResourceExhausted;
    }

    cancellationTickets.emplace(ticket.ticket, CancellationTicket{ticket.context, entry->state, nullptr});
    token = ticket;
    return Status::Ok;
}

Status Runtime::cancellationRequested(detail::Token token, std::uint8_t& requested) {
    const std::lock_guard lock(storedMutex);
    const CancellationTicket* entry = nullptr;
    const auto status = findCancellation(token, TicketKind::cancelToken, entry);

    if (status == Status::Ok) {
        requested = entry->state->requested;
    }

    return status;
}

Status Runtime::subscribeCancellation(detail::Token token, abi::Notification& notification, detail::Token& observer) {
    std::shared_ptr<CancellationState> state;
    std::shared_ptr<CancellationObserver> registered;
    std::unique_lock lock(storedMutex);
    const CancellationTicket* entry = nullptr;
    const auto status = findCancellation(token, TicketKind::cancelToken, entry);

    if (status != Status::Ok) {
        return status;
    }

    state = entry->state;

    if (state->context->closing) {
        return Status::ClosedContext;
    }

    const auto ticket = issue(token.context, TicketKind::cancelObserver);

    if (ticket.ticket == 0) {
        return Status::ResourceExhausted;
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

    return Status::Ok;
}

Status Runtime::requestCancellation(detail::Token source) {
    std::shared_ptr<CancellationState> state;

    {
        const std::lock_guard lock(storedMutex);
        const CancellationTicket* entry = nullptr;
        const auto status = findCancellation(source, TicketKind::cancelSource, entry);

        if (status != Status::Ok) {
            return status;
        }

        state = entry->state;

        if (state->context->closing) {
            return Status::ClosedContext;
        }

        if (state->requested) {
            return Status::Ok;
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

            // An accepted request reaches every observer, even when one of them closes the context.
            if (state->pending.empty()) {
                return Status::Ok;
            }

            observer = std::move(state->pending.front());
            state->pending.pop_front();
            observer->queued = false;
            operation = observer->operation.lock();

            if (!operation) {
                observer->dispatching = true;
            } else if (!operation->terminal) {
                operation->settle(Status::Cancelled);
                discardUnclaimed(*operation, discarded);
                operation->notification.swap(ready);
            }
        }

        if (operation) {
            ready.dispatch();
            dispatchStop(*operation);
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

Status Runtime::releaseCancellation(detail::Token token, TicketKind kind) {
    std::shared_ptr<CancellationState> state;
    Notification discarded;
    const std::lock_guard lock(storedMutex);
    const CancellationTicket* entry = nullptr;
    const auto status = findCancellation(token, kind, entry);

    if (status != Status::Ok) {
        return status;
    }

    state = entry->state;

    if (entry->observer) {
        auto& observer = *entry->observer;

        if (observer.dispatching) {
            return Status::DrainPending;
        }

        if (observer.queued) {
            state->pending.erase(observer.position);
        }

        observer.notification.swap(discarded);
    }

    cancellationTickets.erase(token.ticket);
    return Status::Ok;
}

Status Runtime::findCancellation(detail::Token token, TicketKind kind, const CancellationTicket*& ticket) const {
    const auto status = check(token, kind);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = cancellationTickets.find(token.ticket);

    if (entry == cancellationTickets.end() || entry->second.context != token.context) {
        return Status::StaleHandle;
    }

    ticket = &entry->second;
    return Status::Ok;
}

}  // namespace polyglue
