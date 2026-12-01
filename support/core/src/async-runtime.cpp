#include <array>
#include <cstring>
#include <utility>

#include "async-status.hpp"
#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::validateAsyncBinding(polyglue_token control, polyglue_token owner, polyglue_contract_id contract, std::uint32_t tableSize) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Provider> provider;
    return findAsyncBinding(control, owner, contract, tableSize, context, provider);
}

polyglue_status Runtime::findAsyncBinding(polyglue_token control, polyglue_token owner, polyglue_contract_id contract, std::uint32_t tableSize, std::shared_ptr<Context>& context, std::shared_ptr<Provider>& provider) const {
    const auto foundContext = findAdmission(control, context);

    if (foundContext != POLYGLUE_OK) {
        return foundContext;
    }

    const auto dynamic = check(owner, TicketKind::service) == POLYGLUE_OK;
    const auto foundProvider = dynamic ? findCallable(owner, provider) : findProvider(owner, TicketKind::provider, provider);

    if (foundProvider != POLYGLUE_OK) {
        return foundProvider;
    }

    if (control.context != owner.context) {
        return POLYGLUE_INVALID_ORIGIN;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    return validateContract(*provider, contract, tableSize);
}

polyglue_status Runtime::prepare(polyglue_token control, polyglue_token owner, polyglue_contract_id contract, std::uint32_t tableSize, polyglue_contract_id operationContract, polyglue_async_entry entry, polyglue_async_payload& arguments, polyglue_token& prepared) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<Provider> provider;
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const auto compatible = findAsyncBinding(control, owner, contract, tableSize, context, provider);

    if (compatible != POLYGLUE_OK) {
        return compatible;
    }

    const auto token = issue(control.context, TicketKind::prepared);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    state = std::make_shared<AsyncOperation>(context, operationContract);
    state->work = std::make_shared<AsyncWork>(provider, entry);
    asyncTickets.emplace(token.ticket, AsyncTicket{token.context, state});
    state->work->arguments.accept(arguments);
    state->track();
    prepared = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::start(polyglue_token prepared, const polyglue_token* token, polyglue_token& operation) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    polyglue_async_invocation invocation{};

    {
        const std::lock_guard lock(storedMutex);
        const auto found = findAsync(prepared, TicketKind::prepared, state);

        if (found != POLYGLUE_OK) {
            return found;
        }

        if (state->phase == AsyncPhase::revoked) {
            state->phase = AsyncPhase::used;
            return POLYGLUE_CLOSED_CONTEXT;
        }

        if (state->phase != AsyncPhase::prepared) {
            return POLYGLUE_INVALID_STATE;
        }

        state->phase = AsyncPhase::used;
        state->untrack();
        work = std::move(state->work);

        if (state->context->closing) {
            return POLYGLUE_CLOSED_CONTEXT;
        }

        std::shared_ptr<CancellationState> cancellation;

        if (token != nullptr) {
            const CancellationTicket* ticket = nullptr;
            const auto foundToken = findCancellation(*token, TicketKind::cancelToken, ticket);

            if (foundToken != POLYGLUE_OK) {
                return foundToken;
            }

            if (token->context != prepared.context) {
                return POLYGLUE_INVALID_ORIGIN;
            }

            cancellation = ticket->state;

            if (cancellation->requested) {
                return POLYGLUE_CANCELLED;
            }
        }

        constexpr std::array kinds{TicketKind::operation, TicketKind::completion, TicketKind::execution, TicketKind::delivery};
        std::array<polyglue_token, kinds.size()> owners{};

        for (std::size_t index = 0; index < kinds.size(); ++index) {
            owners[index] = issue(prepared.context, kinds[index]);

            if (owners[index].ticket == 0) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }
        }

        try {
            for (std::size_t index = 0; index < kinds.size(); ++index) {
                const bool reserved = kinds[index] == TicketKind::delivery;
                asyncTickets.emplace(owners[index].ticket, AsyncTicket{prepared.context, state, reserved});
            }

            if (cancellation) {
                auto observer = std::make_shared<CancellationObserver>();
                observer->operation = state;
                observer->position = cancellation->pending.insert(cancellation->pending.end(), observer);
                observer->queued = true;
                state->cancellationObserver = std::move(observer);
                state->cancellation = std::move(cancellation);
            }
        } catch (...) {
            for (const auto owner : owners) {
                asyncTickets.erase(owner.ticket);
            }

            throw;
        }

        state->phase = AsyncPhase::accepted;
        state->work = work;
        state->delivery = owners[3];
        state->track();
        const auto& binding = work->provider->descriptor();
        invocation = {owners[1], owners[2], binding.table, binding.cookie, work->arguments.data()};
        operation = owners[0];
    }

    polyglue_status launched = POLYGLUE_PROVIDER_FAILED;

    try {
        launched = work->entry(&invocation);
    } catch (...) {
        launched = POLYGLUE_PROVIDER_FAILED;
    }

    if (launched != POLYGLUE_OK) {
        polyglue_async_payload empty{};
        const auto failure = AsyncStatus::validOutcome(launched) ? launched : POLYGLUE_PROVIDER_FAILED;
        complete(invocation.completion, state->contract, failure, empty);
        executionEnd(invocation.execution);
        asyncRelease(invocation.execution, TicketKind::execution);
        asyncRelease(invocation.completion, TicketKind::completion);
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::close(polyglue_token control) {
    std::shared_ptr<Context> context;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findContext(control, context);

        if (status != POLYGLUE_OK) {
            return status;
        }

        // The process runtime lives until the process ends.
        if (isProcessContext(control.context)) {
            return POLYGLUE_INVALID_STATE;
        }

        context->closing = true;

        for (auto& [ticket, attachment] : attachments) {
            if (attachment->context == context) {
                attachment->closing = true;
            }
        }
    }

    for (;;) {
        std::shared_ptr<AsyncOperation> state;
        std::shared_ptr<AsyncWork> work;
        AsyncPayload discarded;
        Notification ready;

        {
            const std::lock_guard lock(storedMutex);

            if (context->pendingOperations == nullptr) {
                return context->drained() ? POLYGLUE_OK : POLYGLUE_DRAIN_PENDING;
            }

            state = context->pendingOperations->shared_from_this();

            if (state->phase == AsyncPhase::prepared) {
                state->untrack();
                state->phase = AsyncPhase::revoked;
                work = std::move(state->work);
            } else {
                state->settle(POLYGLUE_CANCELLED);
                discardUnclaimed(*state, discarded);
                state->notification.swap(ready);
            }
        }

        ready.dispatch();
    }
}

polyglue_status Runtime::asyncRelease(polyglue_token token, TicketKind kind) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    AsyncPayload discarded;
    Notification revoked;
    const std::lock_guard lock(storedMutex);
    const auto found = findAsync(token, kind, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    switch (kind) {
        case TicketKind::prepared:
            if (state->phase == AsyncPhase::prepared) {
                state->untrack();
                work = std::move(state->work);
            }
            break;
        case TicketKind::operation:
            state->notification.swap(revoked);

            if (!state->terminal) {
                state->settle(state->stop_requested() ? POLYGLUE_CANCELLED : POLYGLUE_HOST_LOST);
                discardUnclaimed(*state, discarded);
            }
            break;
        case TicketKind::execution:
            if (!state->executionEnded) {
                return POLYGLUE_INVALID_STATE;
            }
            break;
        case TicketKind::delivery:
            if (!state->terminal) {
                state->settle(state->stop_requested() ? POLYGLUE_CANCELLED : POLYGLUE_HOST_LOST);
            }
            state->payload.swap(discarded);
            state->delivery = {};
            break;
        default:
            break;
    }

    asyncTickets.erase(token.ticket);
    return POLYGLUE_OK;
}

polyglue_status Runtime::cancel(polyglue_token operation) {
    std::shared_ptr<AsyncOperation> state;
    AsyncPayload discarded;
    Notification ready;
    std::unique_lock lock(storedMutex);
    const auto found = findAsync(operation, TicketKind::operation, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    if (!state->terminal) {
        state->settle(POLYGLUE_CANCELLED);
        discardUnclaimed(*state, discarded);
        state->notification.swap(ready);
    }

    lock.unlock();
    ready.dispatch();
    return POLYGLUE_OK;
}

polyglue_status Runtime::observe(polyglue_token operation, polyglue_status& terminal) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(operation, TicketKind::operation, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    if (!state->terminal && !state->stop_requested()) {
        return POLYGLUE_NOT_READY;
    }

    terminal = state->terminal.value_or(POLYGLUE_CANCELLED);
    return POLYGLUE_OK;
}

polyglue_status Runtime::watch(polyglue_token operation, polyglue_notification& notification) {
    std::shared_ptr<AsyncOperation> state;
    Notification ready;
    std::unique_lock lock(storedMutex);
    const auto found = findAsync(operation, TicketKind::operation, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    if (state->context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    if (state->watched || state->claimed) {
        return POLYGLUE_INVALID_STATE;
    }

    state->watched = true;
    state->notification.accept(notification);

    if (state->canonical || state->terminal || state->stop_requested()) {
        state->notification.swap(ready);
    }

    lock.unlock();
    ready.dispatch();
    return POLYGLUE_OK;
}

polyglue_status Runtime::complete(polyglue_token completion, polyglue_contract_id operationContract, polyglue_status status, polyglue_async_payload& payload) {
    std::shared_ptr<AsyncOperation> state;
    AsyncPayload incoming;
    Notification ready;
    std::unique_lock lock(storedMutex);
    const auto found = findAsync(completion, TicketKind::completion, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    if (std::memcmp(operationContract.digest, state->contract.digest, sizeof(operationContract.digest)) != 0) {
        return POLYGLUE_INCOMPATIBLE_CONTRACT;
    }

    incoming.accept(payload);

    if (state->terminal == POLYGLUE_CANCELLED || (!state->terminal && state->stop_requested())) {
        return POLYGLUE_CANCELLED;
    }

    if (state->terminal == POLYGLUE_HOST_LOST) {
        return POLYGLUE_HOST_LOST;
    }

    if (state->canonical) {
        return POLYGLUE_INVALID_STATE;
    }

    state->canonical = status;
    state->payload.swap(incoming);
    state->notification.swap(ready);
    lock.unlock();
    ready.dispatch();
    return POLYGLUE_OK;
}

polyglue_status Runtime::retainCompletion(polyglue_token completion, polyglue_token& retained) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(completion, TicketKind::completion, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    const auto token = issue(completion.context, TicketKind::completion);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    asyncTickets.emplace(token.ticket, AsyncTicket{token.context, state});
    retained = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::executionCancelled(polyglue_token execution, std::uint8_t& cancelled) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(execution, TicketKind::execution, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    cancelled = state->stop_requested();
    return POLYGLUE_OK;
}

polyglue_status Runtime::executionEnd(polyglue_token execution) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    Notification ready;
    std::unique_lock lock(storedMutex);
    const auto found = findAsync(execution, TicketKind::execution, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    state->executionEnded = true;
    work = std::move(state->work);

    if (!state->canonical && !state->terminal) {
        state->canonical = POLYGLUE_PROVIDER_FAILED;
        state->notification.swap(ready);
    }

    lock.unlock();
    ready.dispatch();
    return POLYGLUE_OK;
}

polyglue_status Runtime::claimDelivery(polyglue_token operation, polyglue_contract_id operationContract, polyglue_async_delivery& delivery) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(operation, TicketKind::operation, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    if (std::memcmp(operationContract.digest, state->contract.digest, sizeof(operationContract.digest)) != 0) {
        return POLYGLUE_INCOMPATIBLE_CONTRACT;
    }

    if (state->terminal || state->claimed) {
        return state->terminal == POLYGLUE_CANCELLED ? POLYGLUE_CANCELLED : POLYGLUE_INVALID_STATE;
    }

    if (state->stop_requested()) {
        return POLYGLUE_CANCELLED;
    }

    if (!state->canonical) {
        return POLYGLUE_NOT_READY;
    }

    auto& ticket = asyncTickets.at(state->delivery.ticket);
    ticket.reserved = false;
    state->claimed = true;
    delivery = {state->delivery, *state->canonical, state->payload.data()};
    return POLYGLUE_OK;
}

polyglue_status Runtime::commitDelivery(polyglue_token delivery, polyglue_status materialized) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(delivery, TicketKind::delivery, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    if (state->terminal) {
        return state->terminal == POLYGLUE_CANCELLED || state->terminal == POLYGLUE_HOST_LOST ? *state->terminal : POLYGLUE_INVALID_STATE;
    }

    if (state->stop_requested()) {
        return POLYGLUE_CANCELLED;
    }

    state->settle(materialized == POLYGLUE_OK ? *state->canonical : materialized);
    return POLYGLUE_OK;
}

polyglue_status Runtime::findAsync(polyglue_token token, TicketKind kind, std::shared_ptr<AsyncOperation>& operation) const {
    const auto status = check(token, kind);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = asyncTickets.find(token.ticket);

    if (entry == asyncTickets.end() || entry->second.context != token.context || entry->second.reserved) {
        return POLYGLUE_STALE_HANDLE;
    }

    operation = entry->second.operation;
    return POLYGLUE_OK;
}

void Runtime::discardUnclaimed(AsyncOperation& operation, AsyncPayload& discarded) {
    if (!operation.claimed) {
        operation.payload.swap(discarded);
        asyncTickets.erase(operation.delivery.ticket);
        operation.delivery = {};
    }
}

}  // namespace polyglue
