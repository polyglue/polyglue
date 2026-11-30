#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::admitData(polyglue_token scope, std::shared_ptr<Context>& context) {
    const std::lock_guard lock(storedMutex);
    const auto status = findAdmission(scope, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return context->closing ? POLYGLUE_CLOSED_CONTEXT : POLYGLUE_OK;
}

polyglue_status Runtime::createData(polyglue_token scope, std::shared_ptr<DataStorage> storage, polyglue_token& owner) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const auto status = findAdmission(scope, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto token = issue(scope.context, TicketKind::data);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const auto size = storage->size();
    auto* published = storage.get();
    storedData.emplace(token.ticket, DataTicket{std::move(storage), 0, size, true});
    published->owners.fetch_add(1, std::memory_order_relaxed);
    published->accept();
    owner = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::deriveData(polyglue_token owner, std::uint64_t offset, std::uint64_t length, bool whole, polyglue_token& derived) {
    const std::lock_guard lock(storedMutex);
    DataTicket source;
    const auto status = findDataLocked(owner, source);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (contexts.at(owner.context)->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    // A mutable borrow is exclusive, so no new owner appears while it is active.
    if (source.storage->writing) {
        return POLYGLUE_INVALID_STATE;
    }

    if (!whole && (offset > source.length || length > source.length - offset)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto token = issue(owner.context, TicketKind::data);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    auto* storage = source.storage.get();
    storedData.emplace(token.ticket, DataTicket{std::move(source.storage), whole ? source.offset : source.offset + offset, whole ? source.length : length, false});
    storage->owners.fetch_add(1, std::memory_order_relaxed);
    derived = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::findData(polyglue_token owner, DataTicket& ticket) {
    const std::lock_guard lock(storedMutex);
    return findDataLocked(owner, ticket);
}

polyglue_status Runtime::beginDataAccess(polyglue_token owner, bool write, DataTicket& ticket) {
    const std::lock_guard lock(storedMutex);
    const auto status = findDataLocked(owner, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    auto& storage = *ticket.storage;

    if (storage.writing) {
        return POLYGLUE_INVALID_STATE;
    }

    if (write) {
        if (!ticket.writable || storage.owners.load(std::memory_order_acquire) != 1 || storage.leases.load(std::memory_order_acquire) != 0) {
            return POLYGLUE_INVALID_STATE;
        }

        storage.writing = true;
    }

    storage.leases.fetch_add(1, std::memory_order_acq_rel);
    return POLYGLUE_OK;
}

void Runtime::endDataAccess(const DataTicket& ticket, bool write) {
    const std::lock_guard lock(storedMutex);

    if (write) {
        ticket.storage->writing = false;
    }

    ticket.storage->leases.fetch_sub(1, std::memory_order_acq_rel);
}

polyglue_status Runtime::releaseData(polyglue_token owner) {
    DataTicket released;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findDataLocked(owner, released);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (released.storage->writing) {
            return POLYGLUE_INVALID_STATE;
        }

        storedData.erase(owner.ticket);
        released.storage->owners.fetch_sub(1, std::memory_order_acq_rel);
    }

    // The last reference ends here, outside the runtime lock, so the deleter may call back into the runtime.
    released.storage.reset();
    return POLYGLUE_OK;
}

polyglue_status Runtime::findDataLocked(polyglue_token owner, DataTicket& ticket) const {
    const auto status = check(owner, TicketKind::data);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = storedData.find(owner.ticket);

    if (entry == storedData.end() || contexts.find(owner.context) == contexts.end()) {
        return POLYGLUE_STALE_HANDLE;
    }

    ticket = entry->second;
    return POLYGLUE_OK;
}

}  // namespace polyglue
