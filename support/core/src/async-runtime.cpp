#include <array>
#include <cstring>
#include <utility>

#include "async-status.hpp"
#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::validate_async_binding(polyglue_token control, polyglue_token owner, polyglue_contract_id contract, std::uint32_t table_size) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Provider> provider;
    return find_async_binding(control, owner, contract, table_size, context, provider);
}

polyglue_status Runtime::find_async_binding(polyglue_token control, polyglue_token owner, polyglue_contract_id contract, std::uint32_t table_size, std::shared_ptr<Context>& context, std::shared_ptr<Provider>& provider) const {
    const auto found_context = find_admission(control, context);

    if (found_context != POLYGLUE_OK) {
        return found_context;
    }

    const auto dynamic = check(owner, TicketKind::service) == POLYGLUE_OK;
    const auto found_provider = dynamic ? find_callable(owner, provider) : find_provider(owner, TicketKind::provider, provider);

    if (found_provider != POLYGLUE_OK) {
        return found_provider;
    }

    if (control.context != owner.context) {
        return POLYGLUE_INVALID_ORIGIN;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    return validate_contract(*provider, contract, table_size);
}

polyglue_status Runtime::prepare(polyglue_token control, polyglue_token owner, polyglue_contract_id contract, std::uint32_t table_size, polyglue_contract_id operation_contract, polyglue_async_entry entry, polyglue_async_payload& arguments, polyglue_token& prepared) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<Provider> provider;
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    const auto compatible = find_async_binding(control, owner, contract, table_size, context, provider);

    if (compatible != POLYGLUE_OK) {
        return compatible;
    }

    const auto token = issue(control.context, TicketKind::prepared);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    state = std::make_shared<AsyncOperation>(context, operation_contract);
    state->work = std::make_shared<AsyncWork>(provider, entry);
    async_tickets.emplace(token.ticket, AsyncTicket{token.context, state});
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
        const std::lock_guard lock(stored_mutex);
        const auto found = find_async(prepared, TicketKind::prepared, state);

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
            const auto found_token = find_cancellation(*token, TicketKind::cancel_token, ticket);

            if (found_token != POLYGLUE_OK) {
                return found_token;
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
                async_tickets.emplace(owners[index].ticket, AsyncTicket{prepared.context, state, reserved});
            }

            if (cancellation) {
                auto observer = std::make_shared<CancellationObserver>();
                observer->operation = state;
                observer->position = cancellation->pending.insert(cancellation->pending.end(), observer);
                observer->queued = true;
                state->cancellation_observer = std::move(observer);
                state->cancellation = std::move(cancellation);
            }
        } catch (...) {
            for (const auto owner : owners) {
                async_tickets.erase(owner.ticket);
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
        const auto failure = valid_async_outcome(launched) ? launched : POLYGLUE_PROVIDER_FAILED;
        complete(invocation.completion, state->contract, failure, empty);
        execution_end(invocation.execution);
        async_release(invocation.execution, TicketKind::execution);
        async_release(invocation.completion, TicketKind::completion);
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::close(polyglue_token control) {
    std::shared_ptr<Context> context;

    {
        const std::lock_guard lock(stored_mutex);
        const auto status = find_context(control, context);

        if (status != POLYGLUE_OK) {
            return status;
        }

        // The process runtime lives until the process ends.
        if (is_process_context(control.context)) {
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
            const std::lock_guard lock(stored_mutex);

            if (context->pending_operations == nullptr) {
                return context->drained() ? POLYGLUE_OK : POLYGLUE_DRAIN_PENDING;
            }

            state = context->pending_operations->shared_from_this();

            if (state->phase == AsyncPhase::prepared) {
                state->untrack();
                state->phase = AsyncPhase::revoked;
                work = std::move(state->work);
            } else {
                state->settle(POLYGLUE_CANCELLED);
                discard_unclaimed(*state, discarded);
                state->notification.swap(ready);
            }
        }

        ready.dispatch();
    }
}

polyglue_status Runtime::async_release(polyglue_token token, TicketKind kind) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    AsyncPayload discarded;
    Notification revoked;
    const std::lock_guard lock(stored_mutex);
    const auto found = find_async(token, kind, state);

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
                discard_unclaimed(*state, discarded);
            }
            break;
        case TicketKind::execution:
            if (!state->execution_ended) {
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

    async_tickets.erase(token.ticket);
    return POLYGLUE_OK;
}

polyglue_status Runtime::cancel(polyglue_token operation) {
    std::shared_ptr<AsyncOperation> state;
    AsyncPayload discarded;
    Notification ready;
    std::unique_lock lock(stored_mutex);
    const auto found = find_async(operation, TicketKind::operation, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    if (!state->terminal) {
        state->settle(POLYGLUE_CANCELLED);
        discard_unclaimed(*state, discarded);
        state->notification.swap(ready);
    }

    lock.unlock();
    ready.dispatch();
    return POLYGLUE_OK;
}

polyglue_status Runtime::observe(polyglue_token operation, polyglue_status& terminal) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(operation, TicketKind::operation, state);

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
    std::unique_lock lock(stored_mutex);
    const auto found = find_async(operation, TicketKind::operation, state);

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

polyglue_status Runtime::complete(polyglue_token completion, polyglue_contract_id operation_contract, polyglue_status status, polyglue_async_payload& payload) {
    std::shared_ptr<AsyncOperation> state;
    AsyncPayload incoming;
    Notification ready;
    std::unique_lock lock(stored_mutex);
    const auto found = find_async(completion, TicketKind::completion, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    if (std::memcmp(operation_contract.digest, state->contract.digest, sizeof(operation_contract.digest)) != 0) {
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

polyglue_status Runtime::retain_completion(polyglue_token completion, polyglue_token& retained) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(completion, TicketKind::completion, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    const auto token = issue(completion.context, TicketKind::completion);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    async_tickets.emplace(token.ticket, AsyncTicket{token.context, state});
    retained = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::execution_cancelled(polyglue_token execution, std::uint8_t& cancelled) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(execution, TicketKind::execution, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    cancelled = state->stop_requested();
    return POLYGLUE_OK;
}

polyglue_status Runtime::execution_end(polyglue_token execution) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    Notification ready;
    std::unique_lock lock(stored_mutex);
    const auto found = find_async(execution, TicketKind::execution, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    state->execution_ended = true;
    work = std::move(state->work);

    if (!state->canonical && !state->terminal) {
        state->canonical = POLYGLUE_PROVIDER_FAILED;
        state->notification.swap(ready);
    }

    lock.unlock();
    ready.dispatch();
    return POLYGLUE_OK;
}

polyglue_status Runtime::claim_delivery(polyglue_token operation, polyglue_contract_id operation_contract, polyglue_async_delivery& delivery) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(operation, TicketKind::operation, state);

    if (found != POLYGLUE_OK) {
        return found;
    }

    if (std::memcmp(operation_contract.digest, state->contract.digest, sizeof(operation_contract.digest)) != 0) {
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

    auto& ticket = async_tickets.at(state->delivery.ticket);
    ticket.reserved = false;
    state->claimed = true;
    delivery = {state->delivery, *state->canonical, state->payload.data()};
    return POLYGLUE_OK;
}

polyglue_status Runtime::commit_delivery(polyglue_token delivery, polyglue_status materialized) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(delivery, TicketKind::delivery, state);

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

polyglue_status Runtime::find_async(polyglue_token token, TicketKind kind, std::shared_ptr<AsyncOperation>& operation) const {
    const auto status = check(token, kind);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = async_tickets.find(token.ticket);

    if (entry == async_tickets.end() || entry->second.context != token.context || entry->second.reserved) {
        return POLYGLUE_STALE_HANDLE;
    }

    operation = entry->second.operation;
    return POLYGLUE_OK;
}

void Runtime::discard_unclaimed(AsyncOperation& operation, AsyncPayload& discarded) {
    if (!operation.claimed) {
        operation.payload.swap(discarded);
        async_tickets.erase(operation.delivery.ticket);
        operation.delivery = {};
    }
}

}  // namespace polyglue
