#include <polyglue/service.h>

#include <list>
#include <utility>

#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::processContext(polyglue_token& context) {
    const std::lock_guard lock(storedMutex);
    const auto status = openProcessContext();

    if (status != POLYGLUE_OK) {
        return status;
    }

    context = processControl;
    return POLYGLUE_OK;
}

polyglue_status Runtime::setService(const ServiceKey& key, polyglue_token provider) {
    std::vector<std::shared_ptr<Provider>> displaced;
    std::vector<std::shared_ptr<ServiceObserver>> signaled;

    {
        const std::lock_guard lock(storedMutex);

        // A service reference may resolve to its own slot, so only a concrete implementation can be set.
        if (check(provider, TicketKind::service) == POLYGLUE_OK) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        std::shared_ptr<Provider> target;
        auto status = findProvider(provider, TicketKind::provider, target);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (!isProcessContext(provider.context)) {
            return POLYGLUE_INVALID_ORIGIN;
        }

        const auto* host = target->attachment();

        if (host != nullptr && host->closing) {
            return POLYGLUE_CLOSED_ATTACHMENT;
        }

        const polyglue_abi_header* table = nullptr;
        status = selectView(*target, key.contract, key.tableSize, table);

        if (status != POLYGLUE_OK) {
            return status;
        }

        ServiceSlot* slot = nullptr;
        status = services.claim(key, slot);

        if (status != POLYGLUE_OK) {
            return status;
        }

        services.install(*slot, std::move(target), displaced, signaled);
    }

    // The replaced implementation is released after the lock, once its admitted calls let go of it.
    displaced.clear();
    signal(signaled);
    return POLYGLUE_OK;
}

polyglue_status Runtime::clearService(const ServiceKey& key) {
    std::vector<std::shared_ptr<Provider>> displaced;
    std::vector<std::shared_ptr<ServiceObserver>> signaled;

    {
        const std::lock_guard lock(storedMutex);
        ServiceSlot* slot = nullptr;
        const auto status = services.find(key, slot);

        if (status != POLYGLUE_OK || slot == nullptr) {
            return status;
        }

        services.clear(*slot, displaced, signaled);
    }

    displaced.clear();
    signal(signaled);
    return POLYGLUE_OK;
}

polyglue_status Runtime::getService(const ServiceKey& key, polyglue_token& owner) {
    const std::lock_guard lock(storedMutex);
    auto status = openProcessContext();

    if (status != POLYGLUE_OK) {
        return status;
    }

    ServiceSlot* slot = nullptr;
    status = services.claim(key, slot);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto token = issue(processControl.context, TicketKind::service);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    serviceTickets.emplace(token.ticket, ServiceTicket{token.context, key});
    owner = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::containsService(const ServiceKey& key, std::uint8_t& present) {
    const std::lock_guard lock(storedMutex);
    ServiceSlot* slot = nullptr;
    const auto status = services.find(key, slot);

    if (status != POLYGLUE_OK) {
        return status;
    }

    present = slot != nullptr && slot->provider ? 1 : 0;
    return POLYGLUE_OK;
}

polyglue_status Runtime::notifyService(const ServiceKey& key) {
    std::vector<std::shared_ptr<ServiceObserver>> signaled;

    {
        const std::lock_guard lock(storedMutex);
        ServiceSlot* slot = nullptr;
        const auto status = services.find(key, slot);

        if (status != POLYGLUE_OK || slot == nullptr) {
            return status;
        }

        services.signal(*slot, signaled);
    }

    signal(signaled);
    return POLYGLUE_OK;
}

polyglue_status Runtime::observeService(polyglue_token scope, const ServiceKey& key, polyglue_notification& notification, polyglue_token& observation) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Attachment> attachment;
    auto status = findScope(scope, context, attachment);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (!isProcessContext(scope.context)) {
        return POLYGLUE_INVALID_ORIGIN;
    }

    ServiceSlot* slot = nullptr;
    status = services.claim(key, slot);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto token = issue(scope.context, TicketKind::serviceObservation);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    auto observer = std::make_shared<ServiceObserver>(std::move(attachment));
    slot->observers.reserve(slot->observers.size() + 1);
    observationTickets.emplace(token.ticket, observer);
    slot->observers.push_back(observer);
    observer->accept(notification);
    observation = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::closeObservation(polyglue_token observation) {
    Notification released;
    const std::lock_guard lock(storedMutex);
    const auto status = check(observation, TicketKind::serviceObservation);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = observationTickets.find(observation.ticket);

    if (entry == observationTickets.end() || entry->second == nullptr || !isProcessContext(observation.context)) {
        return POLYGLUE_STALE_HANDLE;
    }

    services.removeObserver(entry->second, released);
    observationTickets.erase(entry);
    return POLYGLUE_OK;
}

// Each observer runs outside the lock. A signal that arrives while it runs is delivered once more before it is marked idle.
void Runtime::signal(std::vector<std::shared_ptr<ServiceObserver>>& observers) {
    for (const auto& observer : observers) {
        for (;;) {
            observer->dispatch();
            Notification released;
            const std::lock_guard lock(storedMutex);

            if (!observer->finish(released)) {
                break;
            }
        }
    }
}

polyglue_status Runtime::openProcessContext() {
    if (processControl.ticket != 0) {
        return POLYGLUE_OK;
    }

    auto token = issue(0, TicketKind::context);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    token.context = token.ticket;
    contexts.emplace(token.context, std::make_shared<Context>());
    processControl = token;
    return POLYGLUE_OK;
}

bool Runtime::isProcessContext(std::uint64_t context) const noexcept {
    return processControl.ticket != 0 && context == processControl.context;
}

polyglue_status Runtime::findCallable(polyglue_token token, std::shared_ptr<Provider>& provider) const {
    if (check(token, TicketKind::service) == POLYGLUE_OK) {
        ServiceTicket ticket;
        const auto status = findService(token, ticket);

        if (status != POLYGLUE_OK) {
            return status;
        }

        return services.resolve(ticket.key, provider);
    }

    const auto kind = check(token, TicketKind::lease) == POLYGLUE_OK ? TicketKind::lease : TicketKind::provider;
    return findProvider(token, kind, provider);
}

polyglue_status Runtime::findScope(polyglue_token scope, std::shared_ptr<Context>& context, std::shared_ptr<Attachment>& attachment) const {
    if (check(scope, TicketKind::attachment) == POLYGLUE_OK) {
        const auto status = findAttachment(scope, attachment);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (attachment->closing) {
            return POLYGLUE_CLOSED_ATTACHMENT;
        }

        context = attachment->context;
    } else {
        const auto status = findAdmission(scope, context);

        if (status != POLYGLUE_OK) {
            return status;
        }
    }

    return context->closing ? POLYGLUE_CLOSED_CONTEXT : POLYGLUE_OK;
}

polyglue_status Runtime::findService(polyglue_token token, ServiceTicket& ticket) const {
    const auto status = check(token, TicketKind::service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = serviceTickets.find(token.ticket);

    if (entry == serviceTickets.end() || entry->second.context != token.context || !contexts.contains(token.context)) {
        return POLYGLUE_STALE_HANDLE;
    }

    ticket = entry->second;
    return POLYGLUE_OK;
}

}  // namespace polyglue
