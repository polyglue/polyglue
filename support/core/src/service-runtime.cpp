#include <polyglue/service.h>

#include <list>
#include <utility>

#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::process_context(polyglue_token& context) {
    const std::lock_guard lock(stored_mutex);
    const auto status = open_process_context();

    if (status != POLYGLUE_OK) {
        return status;
    }

    context = process_control;
    return POLYGLUE_OK;
}

polyglue_status Runtime::set_service(const ServiceKey& key, polyglue_token provider) {
    std::vector<std::shared_ptr<Provider>> displaced;
    std::vector<std::shared_ptr<ServiceObserver>> signaled;

    {
        const std::lock_guard lock(stored_mutex);

        // A service reference may resolve to its own slot, so only a concrete implementation can be set.
        if (check(provider, TicketKind::service) == POLYGLUE_OK) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        std::shared_ptr<Provider> target;
        auto status = find_provider(provider, TicketKind::provider, target);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (!is_process_context(provider.context)) {
            return POLYGLUE_INVALID_ORIGIN;
        }

        const auto* host = target->attachment();

        if (host != nullptr && host->closing) {
            return POLYGLUE_CLOSED_ATTACHMENT;
        }

        const polyglue_abi_header* table = nullptr;
        status = select_view(*target, key.contract, key.table_size, table);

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

polyglue_status Runtime::clear_service(const ServiceKey& key) {
    std::vector<std::shared_ptr<Provider>> displaced;
    std::vector<std::shared_ptr<ServiceObserver>> signaled;

    {
        const std::lock_guard lock(stored_mutex);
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

polyglue_status Runtime::get_service(const ServiceKey& key, polyglue_token& owner) {
    const std::lock_guard lock(stored_mutex);
    auto status = open_process_context();

    if (status != POLYGLUE_OK) {
        return status;
    }

    ServiceSlot* slot = nullptr;
    status = services.claim(key, slot);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto token = issue(process_control.context, TicketKind::service);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    service_tickets.emplace(token.ticket, ServiceTicket{token.context, key});
    owner = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::contains_service(const ServiceKey& key, std::uint8_t& present) {
    const std::lock_guard lock(stored_mutex);
    ServiceSlot* slot = nullptr;
    const auto status = services.find(key, slot);

    if (status != POLYGLUE_OK) {
        return status;
    }

    present = slot != nullptr && slot->provider ? 1 : 0;
    return POLYGLUE_OK;
}

polyglue_status Runtime::notify_service(const ServiceKey& key) {
    std::vector<std::shared_ptr<ServiceObserver>> signaled;

    {
        const std::lock_guard lock(stored_mutex);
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

polyglue_status Runtime::observe_service(polyglue_token scope, const ServiceKey& key, polyglue_notification& notification, polyglue_token& observation) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Attachment> attachment;
    auto status = find_scope(scope, context, attachment);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (!is_process_context(scope.context)) {
        return POLYGLUE_INVALID_ORIGIN;
    }

    ServiceSlot* slot = nullptr;
    status = services.claim(key, slot);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto token = issue(scope.context, TicketKind::service_observation);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    auto observer = std::make_shared<ServiceObserver>(std::move(attachment));
    slot->observers.reserve(slot->observers.size() + 1);
    observation_tickets.emplace(token.ticket, observer);
    slot->observers.push_back(observer);
    observer->accept(notification);
    observation = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::close_observation(polyglue_token observation) {
    Notification released;
    const std::lock_guard lock(stored_mutex);
    const auto status = check(observation, TicketKind::service_observation);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = observation_tickets.find(observation.ticket);

    if (entry == observation_tickets.end() || entry->second == nullptr || !is_process_context(observation.context)) {
        return POLYGLUE_STALE_HANDLE;
    }

    services.remove_observer(entry->second, released);
    observation_tickets.erase(entry);
    return POLYGLUE_OK;
}

// Each observer runs outside the lock. A signal that arrives while it runs is delivered once more before it is marked idle.
void Runtime::signal(std::vector<std::shared_ptr<ServiceObserver>>& observers) {
    for (const auto& observer : observers) {
        for (;;) {
            observer->dispatch();
            Notification released;
            const std::lock_guard lock(stored_mutex);

            if (!observer->finish(released)) {
                break;
            }
        }
    }
}

polyglue_status Runtime::open_process_context() {
    if (process_control.ticket != 0) {
        return POLYGLUE_OK;
    }

    auto token = issue(0, TicketKind::context);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    token.context = token.ticket;
    contexts.emplace(token.context, std::make_shared<Context>());
    process_control = token;
    return POLYGLUE_OK;
}

bool Runtime::is_process_context(std::uint64_t context) const noexcept {
    return process_control.ticket != 0 && context == process_control.context;
}

polyglue_status Runtime::find_callable(polyglue_token token, std::shared_ptr<Provider>& provider) const {
    if (check(token, TicketKind::service) == POLYGLUE_OK) {
        ServiceTicket ticket;
        const auto status = find_service(token, ticket);

        if (status != POLYGLUE_OK) {
            return status;
        }

        return services.resolve(ticket.key, provider);
    }

    const auto kind = check(token, TicketKind::lease) == POLYGLUE_OK ? TicketKind::lease : TicketKind::provider;
    return find_provider(token, kind, provider);
}

polyglue_status Runtime::find_scope(polyglue_token scope, std::shared_ptr<Context>& context, std::shared_ptr<Attachment>& attachment) const {
    if (check(scope, TicketKind::attachment) == POLYGLUE_OK) {
        const auto status = find_attachment(scope, attachment);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (attachment->closing) {
            return POLYGLUE_CLOSED_ATTACHMENT;
        }

        context = attachment->context;
    } else {
        const auto status = find_admission(scope, context);

        if (status != POLYGLUE_OK) {
            return status;
        }
    }

    return context->closing ? POLYGLUE_CLOSED_CONTEXT : POLYGLUE_OK;
}

polyglue_status Runtime::find_service(polyglue_token token, ServiceTicket& ticket) const {
    const auto status = check(token, TicketKind::service);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = service_tickets.find(token.ticket);

    if (entry == service_tickets.end() || entry->second.context != token.context || !contexts.contains(token.context)) {
        return POLYGLUE_STALE_HANDLE;
    }

    ticket = entry->second;
    return POLYGLUE_OK;
}

}  // namespace polyglue
