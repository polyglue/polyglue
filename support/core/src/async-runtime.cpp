#include <algorithm>
#include <array>
#include <cstring>
#include <utility>
#include <vector>

#include "async-status.hpp"
#include "runtime.hpp"

namespace polyglue {

Status Runtime::validateAsyncBinding(detail::Token control, detail::Token owner, abi::ContractId contract, std::uint32_t tableSize) {
    const auto created = createService(owner, nullptr);

    if (created != Status::Ok) {
        return created;
    }

    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Provider> provider;
    const abi::AbiHeader* table = nullptr;
    return findAsyncBinding(control, owner, contract, tableSize, context, provider, table);
}

// A provider of a derived interface serves an async operation of a base interface through the base view its table embeds, as a synchronous call does.
Status Runtime::findAsyncBinding(detail::Token control, detail::Token owner, abi::ContractId contract, std::uint32_t tableSize, std::shared_ptr<Context>& context, std::shared_ptr<Provider>& provider, const abi::AbiHeader*& table) const {
    const auto foundContext = findAdmission(control, context);

    if (foundContext != Status::Ok) {
        return foundContext;
    }

    const auto dynamic = check(owner, TicketKind::service) == Status::Ok;
    const auto foundProvider = dynamic ? findCallable(owner, provider) : findProvider(owner, TicketKind::provider, provider);

    if (foundProvider != Status::Ok) {
        return foundProvider;
    }

    if (control.context != owner.context) {
        return Status::InvalidOrigin;
    }

    if (context->closing) {
        return Status::ClosedContext;
    }

    const auto* attachment = provider->attachment();

    if (attachment != nullptr && attachment->closing) {
        return Status::ClosedAttachment;
    }

    return selectView(*provider, contract, tableSize, table);
}

Status Runtime::prepare(detail::Token control, detail::Token owner, abi::ContractId contract, std::uint32_t tableSize, abi::ContractId operationContract, abi::AsyncEntry entry, abi::AsyncPayload& arguments, detail::Token& prepared) {
    const auto created = createService(owner, nullptr);

    if (created != Status::Ok) {
        return created;
    }

    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<Provider> provider;
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const abi::AbiHeader* table = nullptr;
    const auto compatible = findAsyncBinding(control, owner, contract, tableSize, context, provider, table);

    if (compatible != Status::Ok) {
        return compatible;
    }

    const auto token = issue(control.context, TicketKind::prepared);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    state = std::make_shared<AsyncOperation>(context, operationContract);

    if (!state->counted) {
        return Status::ResourceExhausted;
    }

    state->work = std::make_shared<AsyncWork>(provider, table, entry);
    auto* attachment = provider->attachment();
    auto& queue = attachment == nullptr ? context->queuedBytes : attachment->queuedBytes;

    if (!state->work->queued.acquire(queue, arguments.size)) {
        return Status::ResourceExhausted;
    }

    asyncTickets.emplace(token.ticket, AsyncTicket{token.context, state});
    state->work->arguments.accept(arguments);
    state->track();
    prepared = token;
    return Status::Ok;
}

Status Runtime::start(detail::Token prepared, const detail::Token* token, TokenOutput operation) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    abi::AsyncInvocation invocation{};

    {
        const std::lock_guard lock(storedMutex);
        const auto found = findAsync(prepared, TicketKind::prepared, state);

        if (found != Status::Ok) {
            return found;
        }

        if (state->phase == AsyncPhase::revoked) {
            state->phase = AsyncPhase::used;
            return state->refusal;
        }

        if (state->phase != AsyncPhase::prepared) {
            return Status::InvalidState;
        }

        state->phase = AsyncPhase::used;
        state->untrack();
        work = std::move(state->work);

        if (state->context->closing) {
            return Status::ClosedContext;
        }

        std::shared_ptr<CancellationState> cancellation;

        if (token != nullptr) {
            const CancellationTicket* ticket = nullptr;
            const auto foundToken = findCancellation(*token, TicketKind::cancelToken, ticket);

            if (foundToken != Status::Ok) {
                return foundToken;
            }

            if (token->context != prepared.context) {
                return Status::InvalidOrigin;
            }

            cancellation = ticket->state;

            if (cancellation->requested) {
                return Status::Cancelled;
            }
        }

        constexpr std::array kinds{TicketKind::operation, TicketKind::completion, TicketKind::execution, TicketKind::delivery};
        std::array<detail::Token, kinds.size()> owners{};

        for (std::size_t index = 0; index < kinds.size(); ++index) {
            owners[index] = issue(prepared.context, kinds[index]);

            if (owners[index].ticket == 0) {
                return Status::ResourceExhausted;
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
        state->context->traced(abi::traceOperationStarted, 0, state->correlation);
        invocation = {owners[1].abi(), owners[2].abi(), work->table, work->provider->descriptor().cookie, work->arguments.data()};
        operation.publish(owners[0]);
    }

    Status launched = Status::ProviderFailed;

    try {
        launched = static_cast<Status>(work->entry(&invocation));
    } catch (...) {
        launched = Status::ProviderFailed;
    }

    if (launched != Status::Ok) {
        abi::AsyncPayload empty{};
        const auto failure = AsyncStatus::validOutcome(launched) ? launched : Status::ProviderFailed;
        const detail::Token completion(invocation.completion);
        const detail::Token execution(invocation.execution);
        complete(completion, state->contract, failure, empty);
        executionEnd(execution);
        asyncRelease(execution, TicketKind::execution);
        asyncRelease(completion, TicketKind::completion);
    }

    return Status::Ok;
}

Status Runtime::close(detail::Token control) {
    std::shared_ptr<Context> context;
    std::vector<std::shared_ptr<Provider>> revoked;
    std::vector<std::shared_ptr<Stream>> ending;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findContext(control, context);

        if (status != Status::Ok) {
            return status;
        }

        // The process runtime lives until the process ends.
        if (isProcessContext(control.context)) {
            return Status::InvalidState;
        }

        // Every allocation happens before the first change, so a failed close leaves the context open.
        revoked.reserve(pendingTransfers(control.context, nullptr));
        ending.reserve(static_cast<std::size_t>(std::count_if(streams.begin(), streams.end(), [&context](const auto& entry) { return entry.second.second->context() == context; })));

        // Concurrent close requests converge on one transition, so only the first one traces.
        if (!context->closing) {
            context->traced(abi::traceContextClosing);
        }

        context->closing = true;

        for (auto& [ticket, attachment] : attachments) {
            if (attachment->context == context && !attachment->closing) {
                context->traced(abi::traceAttachmentClosing, attachment->correlation);
                attachment->closing = true;
            }
        }

        revokeTransfers(control.context, nullptr, revoked);

        for (const auto& [ticket, entry] : streams) {
            if (entry.second->context() == context) {
                ending.push_back(entry.second);
            }
        }
    }

    // Pending transfers release their providers outside the runtime lock, because a last owner runs the provider's destroy.
    revoked.clear();

    for (const auto& stream : ending) {
        stream->close();
    }

    ending.clear();

    for (;;) {
        std::shared_ptr<AsyncOperation> state;
        std::shared_ptr<AsyncWork> work;
        AsyncPayload discarded;
        Notification ready;

        {
            const std::lock_guard lock(storedMutex);

            if (context->pendingOperations == nullptr) {
                return context->drained() ? Status::Ok : Status::DrainPending;
            }

            state = context->pendingOperations->shared_from_this();

            if (state->phase == AsyncPhase::prepared) {
                state->untrack();
                state->phase = AsyncPhase::revoked;
                work = std::move(state->work);
            } else {
                if (!state->terminal) {
                    state->settle(Status::Cancelled);
                    discardUnclaimed(*state, discarded);
                    state->notification.swap(ready);
                }

                state->detach();
            }
        }

        ready.dispatch();
        dispatchStop(*state);
    }
}

Status Runtime::asyncRelease(detail::Token token, TicketKind kind) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    AsyncPayload discarded;
    Notification revoked;
    const std::lock_guard lock(storedMutex);
    const auto found = findAsync(token, kind, state);

    if (found != Status::Ok) {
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
                state->settle(state->stop_requested() ? Status::Cancelled : Status::HostLost);
                discardUnclaimed(*state, discarded);
            }
            break;
        case TicketKind::execution:
            if (!state->executionEnded) {
                return Status::InvalidState;
            }
            break;
        case TicketKind::delivery:
            if (!state->terminal) {
                state->settle(state->stop_requested() ? Status::Cancelled : Status::HostLost);
            }
            state->payload.swap(discarded);
            state->delivery = {};
            break;
        default:
            break;
    }

    asyncTickets.erase(token.ticket);
    return Status::Ok;
}

Status Runtime::cancel(detail::Token operation) {
    std::shared_ptr<AsyncOperation> state;
    AsyncPayload discarded;
    Notification ready;
    std::unique_lock lock(storedMutex);
    const auto found = findAsync(operation, TicketKind::operation, state);

    if (found != Status::Ok) {
        return found;
    }

    if (state->terminal) {
        return Status::Ok;
    }

    state->context->traced(abi::traceOperationCancelling, 0, state->correlation);
    state->settle(Status::Cancelled);
    discardUnclaimed(*state, discarded);
    state->notification.swap(ready);
    lock.unlock();
    ready.dispatch();
    dispatchStop(*state);
    return Status::Ok;
}

Status Runtime::observe(detail::Token operation, Status& terminal) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(operation, TicketKind::operation, state);

    if (found != Status::Ok) {
        return found;
    }

    if (!state->terminal && !state->stop_requested()) {
        return Status::NotReady;
    }

    terminal = state->terminal.value_or(Status::Cancelled);
    return Status::Ok;
}

Status Runtime::watch(detail::Token operation, abi::Notification& notification) {
    std::shared_ptr<AsyncOperation> state;
    Notification ready;
    std::unique_lock lock(storedMutex);
    const auto found = findAsync(operation, TicketKind::operation, state);

    if (found != Status::Ok) {
        return found;
    }

    if (state->context->closing) {
        return Status::ClosedContext;
    }

    if (state->watched || state->claimed) {
        return Status::InvalidState;
    }

    state->watched = true;
    state->notification.accept(notification);

    if (state->canonical || state->terminal || state->stop_requested()) {
        state->notification.swap(ready);
    }

    lock.unlock();
    ready.dispatch();
    return Status::Ok;
}

Status Runtime::complete(detail::Token completion, abi::ContractId operationContract, Status status, abi::AsyncPayload& payload) {
    std::shared_ptr<AsyncOperation> state;
    AsyncPayload incoming;
    Notification ready;
    std::unique_lock lock(storedMutex);
    const auto found = findAsync(completion, TicketKind::completion, state);

    if (found != Status::Ok) {
        return found;
    }

    if (std::memcmp(operationContract.digest, state->contract.digest, sizeof(operationContract.digest)) != 0) {
        return Status::IncompatibleContract;
    }

    incoming.accept(payload);

    if (state->terminal == Status::Cancelled || (!state->terminal && state->stop_requested())) {
        return Status::Cancelled;
    }

    if (state->terminal == Status::HostLost) {
        return Status::HostLost;
    }

    if (state->canonical) {
        return Status::InvalidState;
    }

    state->canonical = status;
    state->context->traced(abi::traceOperationCompleted, 0, state->correlation, status);
    state->payload.swap(incoming);
    state->notification.swap(ready);
    lock.unlock();
    ready.dispatch();
    return Status::Ok;
}

Status Runtime::retainCompletion(detail::Token completion, detail::Token& retained) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(completion, TicketKind::completion, state);

    if (found != Status::Ok) {
        return found;
    }

    const auto token = issue(completion.context, TicketKind::completion);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    asyncTickets.emplace(token.ticket, AsyncTicket{token.context, state});
    retained = token;
    return Status::Ok;
}

Status Runtime::executionCancelled(detail::Token execution, std::uint8_t& cancelled) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(execution, TicketKind::execution, state);

    if (found != Status::Ok) {
        return found;
    }

    cancelled = state->stop_requested();
    return Status::Ok;
}

Status Runtime::executionEnd(detail::Token execution) {
    std::shared_ptr<AsyncOperation> state;
    std::shared_ptr<AsyncWork> work;
    Notification ready;
    Notification unwatched;
    std::unique_lock lock(storedMutex);
    const auto found = findAsync(execution, TicketKind::execution, state);

    if (found != Status::Ok) {
        return found;
    }

    work = std::move(state->work);
    state->stopNotification.swap(unwatched);

    if (!state->canonical && !state->terminal) {
        state->canonical = Status::ProviderFailed;
        state->notification.swap(ready);
    }

    state->end();
    lock.unlock();
    ready.dispatch();
    return Status::Ok;
}

// Notifies the implementation once when its caller cancels or the context closes, outside the runtime lock. A stop that already happened notifies at once, and ending the execution drops the notification unrun.
Status Runtime::watchExecution(detail::Token execution, abi::Notification& notification) {
    std::shared_ptr<AsyncOperation> state;
    std::unique_lock lock(storedMutex);
    const auto found = findAsync(execution, TicketKind::execution, state);

    if (found != Status::Ok) {
        return found;
    }

    if (state->executionEnded || state->stopNotification.armed()) {
        return Status::InvalidState;
    }

    state->stopNotification.accept(notification);
    const auto stopping = state->stop_requested();
    lock.unlock();

    if (stopping) {
        dispatchStop(*state);
    }

    return Status::Ok;
}

// Takes the watch when it is about to run, so an execution that ended meanwhile dropped it and it never starts after the end. The work stays until the watch returned, so its provider and attachment drain after it.
void Runtime::dispatchStop(AsyncOperation& operation) {
    std::shared_ptr<AsyncWork> work;
    Notification stopped;

    {
        const std::lock_guard lock(storedMutex);
        work = operation.work;
        operation.stopNotification.swap(stopped);
    }

    stopped.dispatch();
}

std::size_t Runtime::countPrepared(const Attachment& host) {
    std::size_t count = 0;

    for (const auto* operation = host.context->pendingOperations; operation != nullptr; operation = operation->next()) {
        count += operation->preparedFor(host) ? 1 : 0;
    }

    return count;
}

// Takes the start right and the captures of every operation prepared for the attachment. The caller reserved the space and releases the captures outside the runtime lock.
void Runtime::revokePrepared(const Attachment& host, std::vector<std::shared_ptr<AsyncWork>>& revoked) {
    auto* operation = host.context->pendingOperations;

    while (operation != nullptr) {
        auto& current = *operation;
        operation = operation->next();

        if (current.preparedFor(host)) {
            current.untrack();
            current.phase = AsyncPhase::revoked;
            current.refusal = Status::ClosedAttachment;
            revoked.push_back(std::move(current.work));
        }
    }
}

Status Runtime::claimDelivery(detail::Token operation, abi::ContractId operationContract, abi::AsyncDelivery& delivery) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(operation, TicketKind::operation, state);

    if (found != Status::Ok) {
        return found;
    }

    if (std::memcmp(operationContract.digest, state->contract.digest, sizeof(operationContract.digest)) != 0) {
        return Status::IncompatibleContract;
    }

    if (state->terminal || state->claimed) {
        return state->terminal == Status::Cancelled ? Status::Cancelled : Status::InvalidState;
    }

    if (state->stop_requested()) {
        return Status::Cancelled;
    }

    if (!state->canonical) {
        return Status::NotReady;
    }

    auto& ticket = asyncTickets.at(state->delivery.ticket);
    ticket.reserved = false;
    state->claimed = true;
    delivery = {state->delivery.abi(), *state->canonical, state->payload.data()};
    return Status::Ok;
}

Status Runtime::commitDelivery(detail::Token delivery, Status materialized) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<AsyncOperation> state;
    const auto found = findAsync(delivery, TicketKind::delivery, state);

    if (found != Status::Ok) {
        return found;
    }

    if (state->terminal) {
        return state->terminal == Status::Cancelled || state->terminal == Status::HostLost ? *state->terminal : Status::InvalidState;
    }

    if (state->stop_requested()) {
        return Status::Cancelled;
    }

    state->settle(materialized == Status::Ok ? *state->canonical : materialized);
    return Status::Ok;
}

Status Runtime::findAsync(detail::Token token, TicketKind kind, std::shared_ptr<AsyncOperation>& operation) const {
    const auto status = check(token, kind);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = asyncTickets.find(token.ticket);

    if (entry == asyncTickets.end() || entry->second.context != token.context || entry->second.reserved) {
        return Status::StaleHandle;
    }

    operation = entry->second.operation;
    return Status::Ok;
}

void Runtime::discardUnclaimed(AsyncOperation& operation, AsyncPayload& discarded) {
    if (!operation.claimed) {
        operation.payload.swap(discarded);
        asyncTickets.erase(operation.delivery.ticket);
        operation.delivery = {};
    }
}

}  // namespace polyglue
