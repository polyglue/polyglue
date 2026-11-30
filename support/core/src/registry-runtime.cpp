#include <polyglue/registry.h>

#include <utility>

#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::select_default(polyglue_token scope, polyglue_token& selection) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Attachment> attachment;
    const auto status = find_scope(scope, context, attachment);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (selected) {
        return POLYGLUE_DUPLICATE_DEFAULT_SELECTION;
    }

    const auto token = issue(scope.context, TicketKind::default_selection);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    selected = DefaultSelection{token.ticket, scope.context, attachment};
    selection = token;
    return POLYGLUE_OK;
}

// Clearing an older selection never removes a newer one.
polyglue_status Runtime::clear_default(polyglue_token selection) {
    const std::lock_guard lock(stored_mutex);
    const auto status = check(selection, TicketKind::default_selection);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (!selected || selected->ticket != selection.ticket) {
        return POLYGLUE_STALE_HANDLE;
    }

    selected.reset();
    return POLYGLUE_OK;
}

polyglue_status Runtime::global_registry(polyglue_token& registry) {
    const std::lock_guard lock(stored_mutex);

    if (!selected) {
        return POLYGLUE_MISSING_DEFAULT_SELECTION;
    }

    return issue_registry(selected->context, primary_registry(selected->context), selected->owner, registry);
}

polyglue_status Runtime::default_registry(polyglue_token scope, polyglue_token& registry) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Attachment> attachment;
    const auto status = find_scope(scope, context, attachment);

    if (status != POLYGLUE_OK) {
        return status;
    }

    return issue_registry(scope.context, primary_registry(scope.context), attachment, registry);
}

polyglue_status Runtime::create_registry(polyglue_token scope, polyglue_token& registry) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Attachment> attachment;
    const auto status = find_scope(scope, context, attachment);

    if (status != POLYGLUE_OK) {
        return status;
    }

    primary_registry(scope.context);
    auto created = std::make_shared<ServiceTable>(scope.context, false);
    auto& owned = registries.at(scope.context);
    owned.push_back(created);
    const auto issued = issue_registry(scope.context, created, attachment, registry);

    if (issued != POLYGLUE_OK) {
        owned.pop_back();
    }

    return issued;
}

polyglue_status Runtime::close_registry(polyglue_token registry) {
    std::vector<std::shared_ptr<Provider>> displaced;

    {
        const std::lock_guard lock(stored_mutex);
        RegistryTicket ticket;
        const auto status = find_registry(registry, ticket);

        if (status != POLYGLUE_OK) {
            return status;
        }

        // The default registry lives until its context shuts down.
        if (ticket.registry->primary()) {
            return POLYGLUE_INVALID_STATE;
        }

        ticket.registry->close(displaced);
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::release_registry(polyglue_token registry) {
    const std::lock_guard lock(stored_mutex);
    RegistryTicket ticket;
    const auto status = find_registry(registry, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    registry_tickets.erase(registry.ticket);
    return POLYGLUE_OK;
}

polyglue_status Runtime::register_service(polyglue_token registry, const ServiceKey& key, polyglue_token provider, std::uint32_t policy, polyglue_token& registration) {
    std::vector<std::shared_ptr<Provider>> displaced;
    const std::lock_guard lock(stored_mutex);
    RegistryTicket ticket;
    auto status = find_registry(registry, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    // A dynamic reference may resolve to its own key, so only a concrete provider can be registered.
    if (check(provider, TicketKind::service) == POLYGLUE_OK) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    std::shared_ptr<Provider> target;
    status = find_provider(provider, TicketKind::provider, target);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (provider.context != registry.context) {
        return POLYGLUE_INVALID_ORIGIN;
    }

    if (contexts.at(registry.context)->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    if (ticket.registry->closed()) {
        return POLYGLUE_CLOSED_REGISTRY;
    }

    const auto* host = target->attachment();

    if ((ticket.owner && ticket.owner->closing) || (host != nullptr && host->closing)) {
        return POLYGLUE_CLOSED_ATTACHMENT;
    }

    const polyglue_abi_header* table = nullptr;
    status = select_view(*target, key.contract, key.table_size, table);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto token = issue(registry.context, TicketKind::registration);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    registration_tickets.emplace(token.ticket, RegistrationTicket{token.context, ticket.registry, token.ticket});
    status = ticket.registry->install(key, ServiceEntry{token.ticket, target, ticket.owner}, policy, displaced);

    if (status != POLYGLUE_OK) {
        registration_tickets.erase(token.ticket);
        return status;
    }

    registration = token;
    return POLYGLUE_OK;
}

// Removal is idempotent while the control lives, so repeating it after removal, replacement or registry close changes nothing.
polyglue_status Runtime::unregister_service(polyglue_token registration) {
    std::vector<std::shared_ptr<Provider>> displaced;
    const std::lock_guard lock(stored_mutex);
    RegistrationTicket ticket;
    const auto status = find_registration(registration, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    ticket.registry->remove(ticket.entry, displaced);
    return POLYGLUE_OK;
}

polyglue_status Runtime::release_registration(polyglue_token registration) {
    std::vector<std::shared_ptr<Provider>> displaced;
    const std::lock_guard lock(stored_mutex);
    RegistrationTicket ticket;
    const auto status = find_registration(registration, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    ticket.registry->remove(ticket.entry, displaced);
    registration_tickets.erase(registration.ticket);
    return POLYGLUE_OK;
}

polyglue_status Runtime::get_service(polyglue_token registry, const ServiceKey& key, std::uint32_t mode, polyglue_token& owner) {
    const std::lock_guard lock(stored_mutex);
    RegistryTicket ticket;
    auto status = find_registry(registry, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (contexts.at(registry.context)->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    if (ticket.registry->closed()) {
        return POLYGLUE_CLOSED_REGISTRY;
    }

    if (mode == POLYGLUE_LOOKUP_DYNAMIC) {
        const auto token = issue(registry.context, TicketKind::service);

        if (token.ticket == 0) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        service_tickets.emplace(token.ticket, ServiceTicket{token.context, ticket.registry, key});
        owner = token;
        return POLYGLUE_OK;
    }

    std::shared_ptr<Provider> provider;
    status = ticket.registry->resolve(key, provider);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto token = issue(registry.context, TicketKind::provider);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    stored_tickets.emplace(token.ticket, Ticket{token.context, provider});
    owner = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::contains_service(polyglue_token registry, const ServiceKey& key, std::uint8_t& present) {
    const std::lock_guard lock(stored_mutex);
    RegistryTicket ticket;
    auto status = find_registry(registry, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (contexts.at(registry.context)->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    bool found = false;
    status = ticket.registry->contains(key, found);
    present = found ? 1 : 0;
    return status;
}

polyglue_status Runtime::find_callable(polyglue_token token, std::shared_ptr<Provider>& provider) const {
    if (check(token, TicketKind::service) == POLYGLUE_OK) {
        ServiceTicket ticket;
        const auto status = find_service(token, ticket);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (contexts.at(token.context)->closing) {
            return POLYGLUE_CLOSED_CONTEXT;
        }

        return ticket.registry->resolve(ticket.key, provider);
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

polyglue_status Runtime::find_registry(polyglue_token token, RegistryTicket& ticket) const {
    const auto status = check(token, TicketKind::registry);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = registry_tickets.find(token.ticket);

    if (entry == registry_tickets.end() || entry->second.context != token.context || !contexts.contains(token.context)) {
        return POLYGLUE_STALE_HANDLE;
    }

    ticket = entry->second;
    return POLYGLUE_OK;
}

polyglue_status Runtime::find_registration(polyglue_token token, RegistrationTicket& ticket) const {
    const auto status = check(token, TicketKind::registration);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = registration_tickets.find(token.ticket);

    if (entry == registration_tickets.end() || entry->second.context != token.context || !contexts.contains(token.context)) {
        return POLYGLUE_STALE_HANDLE;
    }

    ticket = entry->second;
    return POLYGLUE_OK;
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

polyglue_status Runtime::issue_registry(std::uint64_t context, std::shared_ptr<ServiceTable> registry, std::shared_ptr<Attachment> owner, polyglue_token& handle) {
    const auto token = issue(context, TicketKind::registry);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    registry_tickets.emplace(token.ticket, RegistryTicket{context, std::move(registry), std::move(owner)});
    handle = token;
    return POLYGLUE_OK;
}

// The first registry of a context is its default registry, created on first use.
std::shared_ptr<ServiceTable> Runtime::primary_registry(std::uint64_t context) {
    auto& owned = registries[context];

    if (owned.empty()) {
        owned.push_back(std::make_shared<ServiceTable>(context, true));
    }

    return owned.front();
}

void Runtime::remove_registrations(std::uint64_t context, const Attachment& attachment, std::vector<std::shared_ptr<Provider>>& displaced) {
    const auto found = registries.find(context);

    if (found != registries.end()) {
        for (const auto& registry : found->second) {
            registry->remove_attachment(&attachment, displaced);
        }
    }

    if (selected && selected->owner.get() == &attachment) {
        selected.reset();
    }
}

void Runtime::close_registries(std::uint64_t context, std::vector<std::shared_ptr<Provider>>& displaced) {
    const auto found = registries.find(context);

    if (found != registries.end()) {
        for (const auto& registry : found->second) {
            registry->close(displaced);
        }
    }

    if (selected && selected->context == context) {
        selected.reset();
    }
}

}  // namespace polyglue
