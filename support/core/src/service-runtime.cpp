#include <polyglue/service.h>

#include <utility>

#include "runtime.hpp"
#include "service-declarations.hpp"

namespace polyglue {

Status Runtime::processContext(detail::Token& context) {
    const std::lock_guard lock(storedMutex);
    const auto status = openProcessContext();

    if (status != Status::Ok) {
        return status;
    }

    context = processControl;
    return Status::Ok;
}

Status Runtime::setService(const ServiceKey& key, detail::Token provider) {
    std::vector<std::shared_ptr<Provider>> displaced;

    {
        const std::lock_guard lock(storedMutex);

        // A service reference may resolve to its own slot, so only a concrete implementation can be set.
        if (check(provider, TicketKind::service) == Status::Ok) {
            return Status::InvalidArgument;
        }

        std::shared_ptr<Provider> target;
        auto status = findProvider(provider, TicketKind::provider, target);

        if (status != Status::Ok) {
            return status;
        }

        if (!isProcessContext(provider.context)) {
            return Status::InvalidOrigin;
        }

        const auto* host = target->attachment();

        if (host != nullptr && host->closing) {
            return Status::ClosedAttachment;
        }

        const abi::AbiHeader* table = nullptr;
        status = key.named() ? Status::Ok : selectView(*target, key.contract, key.tableSize, table);

        if (status != Status::Ok) {
            return status;
        }

        ServiceSlot* slot = nullptr;
        status = services.claim(key, slot);

        if (status != Status::Ok) {
            return status;
        }

        services.install(*slot, std::move(target), displaced);
        ServiceDeclarations::instance().settle(key.identity);
    }

    // The replaced implementation is released after the lock, once its admitted calls let go of it.
    return Status::Ok;
}

Status Runtime::clearService(const ServiceKey& key) {
    std::vector<std::shared_ptr<Provider>> displaced;

    {
        const std::lock_guard lock(storedMutex);
        ServiceSlot* slot = nullptr;
        const auto status = services.find(key, slot);

        if (status != Status::Ok || slot == nullptr) {
            return status;
        }

        services.clear(*slot, displaced);
    }

    return Status::Ok;
}

Status Runtime::getService(const ServiceKey& key, detail::Token& owner) {
    const std::lock_guard lock(storedMutex);
    auto status = openProcessContext();

    if (status != Status::Ok) {
        return status;
    }

    ServiceSlot* slot = nullptr;
    status = services.claim(key, slot);

    if (status != Status::Ok) {
        return status;
    }

    const auto token = issue(processControl.context, TicketKind::service);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    serviceTickets.emplace(token.ticket, ServiceTicket{token.context, key});
    owner = token;
    return Status::Ok;
}

Status Runtime::containsService(const ServiceKey& key, std::uint8_t& present) {
    const std::lock_guard lock(storedMutex);
    ServiceSlot* slot = nullptr;
    const auto status = services.find(key, slot);

    if (status != Status::Ok) {
        return status;
    }

    present = slot != nullptr && slot->provider ? 1 : 0;
    return Status::Ok;
}

Status Runtime::openProcessContext() {
    if (processControl.ticket != 0) {
        return Status::Ok;
    }

    auto token = issue(0, TicketKind::context);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    token.context = token.ticket;
    contexts.emplace(token.context, std::make_shared<Context>());
    processControl = token;
    return Status::Ok;
}

bool Runtime::isProcessContext(std::uint64_t context) const noexcept {
    return processControl.ticket != 0 && context == processControl.context;
}

// A call through the empty slot of a service the IDL names an implementation for creates that implementation first. Only a call creates it, never a get or a contains, and the creator runs without the runtime lock.
Status Runtime::createService(detail::Token owner, abi::ErrorDetails** details) {
    ServiceKey key;

    if (check(owner, TicketKind::service) != Status::Ok) {
        return Status::Ok;
    }

    {
        const std::lock_guard lock(storedMutex);
        ServiceTicket ticket;
        std::shared_ptr<Provider> provider;

        if (findService(owner, ticket) != Status::Ok || services.resolve(ticket.key, provider) == Status::Ok) {
            return Status::Ok;
        }

        key = ticket.key;
    }

    bool created = false;
    std::string message;
    const auto status = ServiceDeclarations::instance().create(key, created, message);

    if (status != Status::Ok) {
        publishCreation(details, status, key.identity, message);
        return status;
    }

    if (!created) {
        return Status::Ok;
    }

    // A creator that returned Ok must have set the slot, so an empty slot here is a broken creator.
    {
        const std::lock_guard lock(storedMutex);
        std::shared_ptr<Provider> provider;

        if (services.resolve(key, provider) == Status::Ok) {
            return Status::Ok;
        }
    }

    publishCreation(details, Status::InternalError, key.identity, "Creating " + ServiceDeclarations::instance().implementation(key.identity) + " returned without setting the service. The generated creator must set it, so regenerate the bindings of " + key.identity);
    return Status::InternalError;
}

void Runtime::publishCreation(abi::ErrorDetails** details, Status status, const std::string& identity, const std::string& message) {
    const abi::BytesView operation{reinterpret_cast<const std::uint8_t*>(identity.data()), identity.size()};
    const abi::BytesView phase{reinterpret_cast<const std::uint8_t*>("create"), 6};
    const abi::BytesView text{reinterpret_cast<const std::uint8_t*>(message.data()), message.size()};
    polyglue_error_details_publish(details, status, operation, phase, text);
}

Status Runtime::findCallable(detail::Token token, std::shared_ptr<Provider>& provider) const {
    if (check(token, TicketKind::service) == Status::Ok) {
        ServiceTicket ticket;
        const auto status = findService(token, ticket);

        if (status != Status::Ok) {
            return status;
        }

        return services.resolve(ticket.key, provider);
    }

    const auto kind = check(token, TicketKind::lease) == Status::Ok ? TicketKind::lease : TicketKind::provider;
    return findProvider(token, kind, provider);
}

Status Runtime::findService(detail::Token token, ServiceTicket& ticket) const {
    const ServiceTicket* found = nullptr;
    const auto status = findServiceTicket(token, found);

    if (status != Status::Ok) {
        return status;
    }

    ticket = *found;
    return usable(found->holder);
}

Status Runtime::findServiceTicket(detail::Token token, const ServiceTicket*& ticket) const {
    const auto status = check(token, TicketKind::service);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = serviceTickets.find(token.ticket);

    if (entry == serviceTickets.end() || entry->second.context != token.context || !contexts.contains(token.context)) {
        return Status::StaleHandle;
    }

    ticket = &entry->second;
    return Status::Ok;
}

}  // namespace polyglue
