#include "runtime.hpp"

namespace polyglue {

Status Runtime::admitData(detail::Token scope, std::shared_ptr<Context>& context) {
    const std::lock_guard lock(storedMutex);
    const auto status = findAdmission(scope, context);

    if (status != Status::Ok) {
        return status;
    }

    return context->closing ? Status::ClosedContext : Status::Ok;
}

Status Runtime::createData(detail::Token scope, std::shared_ptr<DataStorage> storage, detail::Token& owner) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const auto status = findAdmission(scope, context);

    if (status != Status::Ok) {
        return status;
    }

    if (context->closing) {
        return Status::ClosedContext;
    }

    const auto token = issue(scope.context, TicketKind::data);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    if (!storage->counted()) {
        return Status::ResourceExhausted;
    }

    const auto size = storage->size();
    auto* published = storage.get();
    storedData.emplace(token.ticket, DataTicket{std::move(storage), 0, size, true});
    published->owners.fetch_add(1, std::memory_order_relaxed);
    published->accept();
    owner = token;
    return Status::Ok;
}

Status Runtime::deriveData(detail::Token owner, std::uint64_t offset, std::uint64_t length, bool whole, detail::Token& derived) {
    const std::lock_guard lock(storedMutex);
    DataTicket source;
    const auto status = findDataLocked(owner, source);

    if (status != Status::Ok) {
        return status;
    }

    if (contexts.at(owner.context)->closing) {
        return Status::ClosedContext;
    }

    // A mutable borrow is exclusive, so no new owner appears while it is active.
    if (source.storage->writing) {
        return Status::InvalidState;
    }

    if (!whole && (offset > source.length || length > source.length - offset)) {
        return Status::InvalidArgument;
    }

    const auto token = issue(owner.context, TicketKind::data);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    auto* storage = source.storage.get();
    storedData.emplace(token.ticket, DataTicket{std::move(source.storage), whole ? source.offset : source.offset + offset, whole ? source.length : length, false});
    storage->owners.fetch_add(1, std::memory_order_relaxed);
    derived = token;
    return Status::Ok;
}

Status Runtime::findData(detail::Token owner, DataTicket& ticket) {
    const std::lock_guard lock(storedMutex);
    return findDataLocked(owner, ticket);
}

Status Runtime::beginDataAccess(detail::Token owner, bool write, DataTicket& ticket) {
    const std::lock_guard lock(storedMutex);
    const auto status = findDataLocked(owner, ticket);

    if (status != Status::Ok) {
        return status;
    }

    auto& storage = *ticket.storage;

    if (storage.writing) {
        return Status::InvalidState;
    }

    if (write) {
        if (!ticket.writable || storage.owners.load(std::memory_order_acquire) != 1 || storage.leases.load(std::memory_order_acquire) != 0) {
            return Status::InvalidState;
        }

        storage.writing = true;
    }

    storage.leases.fetch_add(1, std::memory_order_acq_rel);
    return Status::Ok;
}

void Runtime::endDataAccess(const DataTicket& ticket, bool write) {
    const std::lock_guard lock(storedMutex);

    if (write) {
        ticket.storage->writing = false;
    }

    ticket.storage->leases.fetch_sub(1, std::memory_order_acq_rel);
}

Status Runtime::releaseData(detail::Token owner) {
    DataTicket released;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findDataLocked(owner, released);

        if (status != Status::Ok) {
            return status;
        }

        if (released.storage->writing) {
            return Status::InvalidState;
        }

        storedData.erase(owner.ticket);
        released.storage->owners.fetch_sub(1, std::memory_order_acq_rel);
    }

    // The last reference ends here, outside the runtime lock, so the deleter may call back into the runtime.
    released.storage.reset();
    return Status::Ok;
}

Status Runtime::findDataLocked(detail::Token owner, DataTicket& ticket) const {
    const auto status = check(owner, TicketKind::data);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = storedData.find(owner.ticket);

    if (entry == storedData.end() || contexts.find(owner.context) == contexts.end()) {
        return Status::StaleHandle;
    }

    ticket = entry->second;
    return Status::Ok;
}

}  // namespace polyglue
