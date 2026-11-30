#include <array>
#include <cstring>
#include <utility>

#include "async-status.hpp"
#include "runtime.hpp"

namespace polyglue {

pg_status Runtime::validate_async_binding(pg_token control, pg_token owner, pg_contract_id contract, std::uint32_t table_size) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Context> context;
    std::shared_ptr<Provider> provider;
    return find_async_binding(control, owner, contract, table_size, context, provider);
}

pg_status Runtime::find_async_binding(pg_token control, pg_token owner, pg_contract_id contract, std::uint32_t table_size, std::shared_ptr<Context>& context, std::shared_ptr<Provider>& provider) const {
    const auto found_context = find_context(control, context);

    if (found_context != PG_OK) {
        return found_context;
    }

    const auto found_provider = find_provider(owner, TicketKind::provider, provider);

    if (found_provider != PG_OK) {
        return found_provider;
    }

    if (control.context != owner.context) {
        return PG_INVALID_ORIGIN;
    }

    if (context->closing) {
        return PG_CLOSED_CONTEXT;
    }

    return validate_contract(*provider, contract, table_size);
}

pg_status Runtime::prepare(pg_token control, pg_token owner, pg_contract_id contract, std::uint32_t table_size, pg_contract_id operation_contract, pg_async_entry entry, pg_async_payload& arguments, pg_token& prepared) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<Provider> provider;
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Context> context;
    const auto compatible = find_async_binding(control, owner, contract, table_size, context, provider);

    if (compatible != PG_OK) {
        return compatible;
    }

    const auto token = issue(control.context, TicketKind::prepared);

    if (token.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    state = std::make_shared<AsyncOperation>(context, operation_contract);
    state->work = std::make_shared<AsyncWork>(provider, entry);
    async_tickets_.emplace(token.ticket, AsyncTicket{token.context, state});
    state->work->arguments.accept(arguments);
    state->track();
    prepared = token;
    return PG_OK;
}

pg_status Runtime::start(pg_token prepared, const pg_token* token, pg_token& operation) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    pg_async_invocation invocation{};

    {
        const std::lock_guard lock(mutex_);
        const auto found = find_async(prepared, TicketKind::prepared, state);

        if (found != PG_OK) {
            return found;
        }

        if (state->phase == AsyncPhase::revoked) {
            state->phase = AsyncPhase::used;
            return PG_CLOSED_CONTEXT;
        }

        if (state->phase != AsyncPhase::prepared) {
            return PG_INVALID_STATE;
        }

        state->phase = AsyncPhase::used;
        state->untrack();
        work = std::move(state->work);

        if (state->context->closing) {
            return PG_CLOSED_CONTEXT;
        }

        std::shared_ptr<CancellationState> cancellation;

        if (token != nullptr) {
            const CancellationTicket* ticket = nullptr;
            const auto found_token = find_cancellation(*token, TicketKind::cancel_token, ticket);

            if (found_token != PG_OK) {
                return found_token;
            }

            if (token->context != prepared.context) {
                return PG_INVALID_ORIGIN;
            }

            cancellation = ticket->state;

            if (cancellation->requested) {
                return PG_CANCELLED;
            }
        }

        constexpr std::array kinds{TicketKind::operation, TicketKind::completion, TicketKind::execution, TicketKind::delivery};
        std::array<pg_token, kinds.size()> owners{};

        for (std::size_t index = 0; index < kinds.size(); ++index) {
            owners[index] = issue(prepared.context, kinds[index]);

            if (owners[index].ticket == 0) {
                return PG_RESOURCE_EXHAUSTED;
            }
        }

        try {
            for (std::size_t index = 0; index < kinds.size(); ++index) {
                const bool reserved = kinds[index] == TicketKind::delivery;
                async_tickets_.emplace(owners[index].ticket, AsyncTicket{prepared.context, state, reserved});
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
                async_tickets_.erase(owner.ticket);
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

    pg_status launched = PG_PROVIDER_FAILED;

    try {
        launched = work->entry(&invocation);
    } catch (...) {
        launched = PG_PROVIDER_FAILED;
    }

    if (launched != PG_OK) {
        pg_async_payload empty{};
        const auto failure = valid_async_outcome(launched) ? launched : PG_PROVIDER_FAILED;
        complete(invocation.completion, state->contract, failure, empty);
        execution_end(invocation.execution);
        async_release(invocation.execution, TicketKind::execution);
        async_release(invocation.completion, TicketKind::completion);
    }

    return PG_OK;
}

pg_status Runtime::close(pg_token control) {
    std::shared_ptr<Context> context;

    {
        const std::lock_guard lock(mutex_);
        const auto status = find_context(control, context);

        if (status != PG_OK) {
            return status;
        }

        context->closing = true;

        for (auto& [ticket, attachment] : attachments_) {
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
            const std::lock_guard lock(mutex_);

            if (context->pending_operations == nullptr) {
                return context->drained() ? PG_OK : PG_DRAIN_PENDING;
            }

            state = context->pending_operations->shared_from_this();

            if (state->phase == AsyncPhase::prepared) {
                state->untrack();
                state->phase = AsyncPhase::revoked;
                work = std::move(state->work);
            } else {
                state->settle(PG_CANCELLED);
                discard_unclaimed(*state, discarded);
                state->notification.swap(ready);
            }
        }

        ready.dispatch();
    }
}

pg_status Runtime::async_release(pg_token token, TicketKind kind) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    AsyncPayload discarded;
    Notification revoked;
    const std::lock_guard lock(mutex_);
    const auto found = find_async(token, kind, state);

    if (found != PG_OK) {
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
                state->settle(state->stop_requested() ? PG_CANCELLED : PG_HOST_LOST);
                discard_unclaimed(*state, discarded);
            }
            break;
        case TicketKind::execution:
            if (!state->execution_ended) {
                return PG_INVALID_STATE;
            }
            break;
        case TicketKind::delivery:
            if (!state->terminal) {
                state->settle(state->stop_requested() ? PG_CANCELLED : PG_HOST_LOST);
            }
            state->payload.swap(discarded);
            state->delivery = {};
            break;
        default:
            break;
    }

    async_tickets_.erase(token.ticket);
    return PG_OK;
}

pg_status Runtime::cancel(pg_token operation) {
    std::shared_ptr<AsyncOperation> state;
    AsyncPayload discarded;
    Notification ready;
    std::unique_lock lock(mutex_);
    const auto found = find_async(operation, TicketKind::operation, state);

    if (found != PG_OK) {
        return found;
    }

    if (!state->terminal) {
        state->settle(PG_CANCELLED);
        discard_unclaimed(*state, discarded);
        state->notification.swap(ready);
    }

    lock.unlock();
    ready.dispatch();
    return PG_OK;
}

pg_status Runtime::observe(pg_token operation, pg_status& terminal) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(operation, TicketKind::operation, state);

    if (found != PG_OK) {
        return found;
    }

    if (!state->terminal && !state->stop_requested()) {
        return PG_NOT_READY;
    }

    terminal = state->terminal.value_or(PG_CANCELLED);
    return PG_OK;
}

pg_status Runtime::watch(pg_token operation, pg_notification& notification) {
    std::shared_ptr<AsyncOperation> state;
    Notification ready;
    std::unique_lock lock(mutex_);
    const auto found = find_async(operation, TicketKind::operation, state);

    if (found != PG_OK) {
        return found;
    }

    if (state->context->closing) {
        return PG_CLOSED_CONTEXT;
    }

    if (state->watched || state->claimed) {
        return PG_INVALID_STATE;
    }

    state->watched = true;
    state->notification.accept(notification);

    if (state->canonical || state->terminal || state->stop_requested()) {
        state->notification.swap(ready);
    }

    lock.unlock();
    ready.dispatch();
    return PG_OK;
}

pg_status Runtime::complete(pg_token completion, pg_contract_id operation_contract, pg_status status, pg_async_payload& payload) {
    std::shared_ptr<AsyncOperation> state;
    AsyncPayload incoming;
    Notification ready;
    std::unique_lock lock(mutex_);
    const auto found = find_async(completion, TicketKind::completion, state);

    if (found != PG_OK) {
        return found;
    }

    if (std::memcmp(operation_contract.digest, state->contract.digest, sizeof(operation_contract.digest)) != 0) {
        return PG_INCOMPATIBLE_CONTRACT;
    }

    incoming.accept(payload);

    if (state->terminal == PG_CANCELLED || (!state->terminal && state->stop_requested())) {
        return PG_CANCELLED;
    }

    if (state->terminal == PG_HOST_LOST) {
        return PG_HOST_LOST;
    }

    if (state->canonical) {
        return PG_INVALID_STATE;
    }

    state->canonical = status;
    state->payload.swap(incoming);
    state->notification.swap(ready);
    lock.unlock();
    ready.dispatch();
    return PG_OK;
}

pg_status Runtime::retain_completion(pg_token completion, pg_token& retained) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(completion, TicketKind::completion, state);

    if (found != PG_OK) {
        return found;
    }

    const auto token = issue(completion.context, TicketKind::completion);

    if (token.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    async_tickets_.emplace(token.ticket, AsyncTicket{token.context, state});
    retained = token;
    return PG_OK;
}

pg_status Runtime::execution_cancelled(pg_token execution, std::uint8_t& cancelled) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(execution, TicketKind::execution, state);

    if (found != PG_OK) {
        return found;
    }

    cancelled = state->stop_requested();
    return PG_OK;
}

pg_status Runtime::execution_end(pg_token execution) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    Notification ready;
    std::unique_lock lock(mutex_);
    const auto found = find_async(execution, TicketKind::execution, state);

    if (found != PG_OK) {
        return found;
    }

    state->execution_ended = true;
    work = std::move(state->work);

    if (!state->canonical && !state->terminal) {
        state->canonical = PG_PROVIDER_FAILED;
        state->notification.swap(ready);
    }

    lock.unlock();
    ready.dispatch();
    return PG_OK;
}

pg_status Runtime::claim_delivery(pg_token operation, pg_contract_id operation_contract, pg_async_delivery& delivery) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(operation, TicketKind::operation, state);

    if (found != PG_OK) {
        return found;
    }

    if (std::memcmp(operation_contract.digest, state->contract.digest, sizeof(operation_contract.digest)) != 0) {
        return PG_INCOMPATIBLE_CONTRACT;
    }

    if (state->terminal || state->claimed) {
        return state->terminal == PG_CANCELLED ? PG_CANCELLED : PG_INVALID_STATE;
    }

    if (state->stop_requested()) {
        return PG_CANCELLED;
    }

    if (!state->canonical) {
        return PG_NOT_READY;
    }

    auto& ticket = async_tickets_.at(state->delivery.ticket);
    ticket.reserved = false;
    state->claimed = true;
    delivery = {state->delivery, *state->canonical, state->payload.data()};
    return PG_OK;
}

pg_status Runtime::commit_delivery(pg_token delivery, pg_status materialized) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<AsyncOperation> state;
    const auto found = find_async(delivery, TicketKind::delivery, state);

    if (found != PG_OK) {
        return found;
    }

    if (state->terminal) {
        return state->terminal == PG_CANCELLED || state->terminal == PG_HOST_LOST ? *state->terminal : PG_INVALID_STATE;
    }

    if (state->stop_requested()) {
        return PG_CANCELLED;
    }

    state->settle(materialized == PG_OK ? *state->canonical : materialized);
    return PG_OK;
}

pg_status Runtime::find_async(pg_token token, TicketKind kind, std::shared_ptr<AsyncOperation>& operation) const {
    const auto status = check(token, kind);

    if (status != PG_OK) {
        return status;
    }

    const auto entry = async_tickets_.find(token.ticket);

    if (entry == async_tickets_.end() || entry->second.context != token.context || entry->second.reserved) {
        return PG_STALE_HANDLE;
    }

    operation = entry->second.operation;
    return PG_OK;
}

void Runtime::discard_unclaimed(AsyncOperation& operation, AsyncPayload& discarded) {
    if (!operation.claimed) {
        operation.payload.swap(discarded);
        async_tickets_.erase(operation.delivery.ticket);
        operation.delivery = {};
    }
}

}  // namespace polyglue
