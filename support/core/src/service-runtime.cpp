#include <polyglue/service.h>

#include <list>
#include <utility>

#include "runtime.hpp"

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
    std::vector<std::shared_ptr<ServiceObserver>> signaled;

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

        const polyglue_abi_header* table = nullptr;
        status = selectView(*target, key.contract, key.tableSize, table);

        if (status != Status::Ok) {
            return status;
        }

        ServiceSlot* slot = nullptr;
        status = services.claim(key, slot);

        if (status != Status::Ok) {
            return status;
        }

        services.install(*slot, std::move(target), displaced, signaled);
    }

    // The replaced implementation is released after the lock, once its admitted calls let go of it.
    displaced.clear();
    signal(signaled);
    return Status::Ok;
}

Status Runtime::clearService(const ServiceKey& key) {
    std::vector<std::shared_ptr<Provider>> displaced;
    std::vector<std::shared_ptr<ServiceObserver>> signaled;

    {
        const std::lock_guard lock(storedMutex);
        ServiceSlot* slot = nullptr;
        const auto status = services.find(key, slot);

        if (status != Status::Ok || slot == nullptr) {
            return status;
        }

        services.clear(*slot, displaced, signaled);
    }

    displaced.clear();
    signal(signaled);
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

Status Runtime::notifyService(const ServiceKey& key) {
    std::vector<std::shared_ptr<ServiceObserver>> signaled;

    {
        const std::lock_guard lock(storedMutex);
        ServiceSlot* slot = nullptr;
        const auto status = services.find(key, slot);

        if (status != Status::Ok || slot == nullptr) {
            return status;
        }

        services.signal(*slot, signaled);
    }

    signal(signaled);
    return Status::Ok;
}

Status Runtime::observeService(detail::Token scope, const ServiceKey& key, polyglue_notification& notification, detail::Token& observation) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Attachment> attachment;
    auto status = findScope(scope, context, attachment);

    if (status != Status::Ok) {
        return status;
    }

    if (!isProcessContext(scope.context)) {
        return Status::InvalidOrigin;
    }

    ServiceSlot* slot = nullptr;
    status = services.claim(key, slot);

    if (status != Status::Ok) {
        return status;
    }

    const auto token = issue(scope.context, TicketKind::serviceObservation);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    auto observer = std::make_shared<ServiceObserver>(std::move(attachment));
    slot->observers.reserve(slot->observers.size() + 1);
    observationTickets.emplace(token.ticket, observer);
    slot->observers.push_back(observer);
    observer->accept(notification);
    observation = token;
    return Status::Ok;
}

Status Runtime::closeObservation(detail::Token observation) {
    Notification released;
    const std::lock_guard lock(storedMutex);
    const auto status = check(observation, TicketKind::serviceObservation);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = observationTickets.find(observation.ticket);

    if (entry == observationTickets.end() || entry->second == nullptr || !isProcessContext(observation.context)) {
        return Status::StaleHandle;
    }

    services.removeObserver(entry->second, released);
    observationTickets.erase(entry);
    return Status::Ok;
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

Status Runtime::findScope(detail::Token scope, std::shared_ptr<Context>& context, std::shared_ptr<Attachment>& attachment) const {
    if (check(scope, TicketKind::attachment) == Status::Ok) {
        const auto status = findAttachment(scope, attachment);

        if (status != Status::Ok) {
            return status;
        }

        if (attachment->closing) {
            return Status::ClosedAttachment;
        }

        context = attachment->context;
    } else {
        const auto status = findAdmission(scope, context);

        if (status != Status::Ok) {
            return status;
        }
    }

    return context->closing ? Status::ClosedContext : Status::Ok;
}

Status Runtime::findService(detail::Token token, ServiceTicket& ticket) const {
    const auto status = check(token, TicketKind::service);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = serviceTickets.find(token.ticket);

    if (entry == serviceTickets.end() || entry->second.context != token.context || !contexts.contains(token.context)) {
        return Status::StaleHandle;
    }

    ticket = entry->second;
    return Status::Ok;
}

}  // namespace polyglue
