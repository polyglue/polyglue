#include "runtime.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <list>
#include <random>
#include <utility>

namespace polyglue {
namespace {

constexpr auto ticket_kind_bits = 5;
constexpr auto ticket_kind_mask = (std::uint64_t{1} << ticket_kind_bits) - 1;

std::array<std::uint64_t, 2> new_origin() {
    std::random_device source;
    std::uniform_int_distribution<std::uint64_t> draw;
    return {draw(source), draw(source)};
}

}  // namespace

Runtime::Runtime() : stored_origin(new_origin()) {}

// The runtime is never destroyed: provider deleters belong to other languages that may already be gone when static destructors run.
Runtime& Runtime::instance() {
    static auto* const runtime = new Runtime();
    return *runtime;
}

polyglue_status Runtime::open(polyglue_token& control) {
    const std::lock_guard lock(stored_mutex);
    auto token = issue(0, TicketKind::context);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    token.context = token.ticket;
    contexts.emplace(token.context, std::make_shared<Context>());
    control = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::release_context(polyglue_token control) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    const auto status = find_context(control, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (!context->closing) {
        return POLYGLUE_INVALID_STATE;
    }

    if (!context->drained()) {
        return POLYGLUE_DRAIN_PENDING;
    }

    contexts.erase(control.context);
    return POLYGLUE_OK;
}

polyglue_status Runtime::create(polyglue_token scope, const polyglue_provider_descriptor& descriptor, polyglue_token& owner) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Attachment> attachment;
    auto status = check(scope, TicketKind::attachment) == POLYGLUE_OK ? find_attachment(scope, attachment) : find_admission(scope, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (attachment) {
        if (attachment->closing) {
            return POLYGLUE_CLOSED_ATTACHMENT;
        }

        context = attachment->context;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto token = issue(scope.context, TicketKind::provider);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    auto provider = std::make_shared<Provider>(context, attachment, descriptor);
    stored_tickets.emplace(token.ticket, Ticket{token.context, provider});
    provider->accept();
    owner = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::reference_context(polyglue_token ticket, polyglue_token& reference) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Provider> provider;
    std::shared_ptr<Attachment> attachment;
    auto status = find_admission(ticket, context);

    if (status == POLYGLUE_WRONG_HANDLE_KIND && check(ticket, TicketKind::attachment) == POLYGLUE_OK) {
        status = find_attachment(ticket, attachment);

        if (status == POLYGLUE_OK && attachment->closing) {
            return POLYGLUE_CLOSED_ATTACHMENT;
        }

        context = status == POLYGLUE_OK ? attachment->context : nullptr;
    } else if (status == POLYGLUE_WRONG_HANDLE_KIND && check(ticket, TicketKind::stream_producer) == POLYGLUE_OK) {
        // A producer offering references exports them in the stream's context.
        std::shared_ptr<Stream> stream;
        status = find_stream_locked(ticket, TicketKind::stream_producer, stream);
        context = status == POLYGLUE_OK ? stream->context() : nullptr;
    } else if (status == POLYGLUE_WRONG_HANDLE_KIND && check(ticket, TicketKind::completion) == POLYGLUE_OK) {
        // A provider completing an async operation can export references for its result in the operation's context.
        std::shared_ptr<AsyncOperation> operation;
        status = find_async(ticket, TicketKind::completion, operation);
        context = status == POLYGLUE_OK ? operation->context : nullptr;
    } else if (status == POLYGLUE_WRONG_HANDLE_KIND && check(ticket, TicketKind::service) == POLYGLUE_OK) {
        ServiceTicket service;
        status = find_service(ticket, service);
        context = status == POLYGLUE_OK ? contexts.at(ticket.context) : nullptr;
    } else if (status == POLYGLUE_WRONG_HANDLE_KIND) {
        status = find_provider(ticket, TicketKind::provider, provider);
        context = status == POLYGLUE_OK ? contexts.at(ticket.context) : nullptr;
    }

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto token = issue(ticket.context, TicketKind::context_reference);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    stored_references.emplace(token.ticket, context);
    context->live_references.fetch_add(1, std::memory_order_relaxed);
    reference = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::release_reference(polyglue_token reference) {
    const std::lock_guard lock(stored_mutex);
    const auto status = check(reference, TicketKind::context_reference);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = stored_references.find(reference.ticket);

    if (entry == stored_references.end() || contexts.find(reference.context) == contexts.end() || contexts.at(reference.context) != entry->second) {
        return POLYGLUE_STALE_HANDLE;
    }

    const auto context = entry->second;
    stored_references.erase(entry);
    context->retire(context->live_references);
    return POLYGLUE_OK;
}

polyglue_status Runtime::attach(polyglue_token scope, const polyglue_executor& owner, polyglue_token& attachment) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    const auto status = find_admission(scope, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto token = issue(scope.context, TicketKind::attachment);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    // Allocation and insertion finish before the counter, the executor ownership and the output change, so a failure publishes nothing.
    auto binding = std::make_shared<ExecutorBinding>(owner);
    attachments.emplace(token.ticket, std::make_shared<Attachment>(context, binding));
    binding->accept();
    context->live_attachments.fetch_add(1, std::memory_order_relaxed);
    attachment = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::bind_executor(polyglue_token token, const std::string& name, const polyglue_executor& executor) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Attachment> attachment;
    const auto status = find_attachment(token, attachment);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (attachment->closing) {
        return POLYGLUE_CLOSED_ATTACHMENT;
    }

    if (name == "owner" || attachment->named.contains(name)) {
        return POLYGLUE_INVALID_STATE;
    }

    auto binding = std::make_shared<ExecutorBinding>(executor);
    attachment->named.emplace(name, binding);
    binding->accept();
    return POLYGLUE_OK;
}

polyglue_status Runtime::resolve_executor(polyglue_token token, const std::string& name, std::shared_ptr<ExecutorBinding>& executor) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Attachment> attachment;
    const auto status = find_attachment(token, attachment);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (attachment->closing) {
        return POLYGLUE_CLOSED_ATTACHMENT;
    }

    if (name == "owner") {
        executor = attachment->owner;
        return POLYGLUE_OK;
    }

    const auto entry = attachment->named.find(name);

    if (entry == attachment->named.end()) {
        return name == "main" ? POLYGLUE_UNAVAILABLE_PLATFORM : POLYGLUE_INVALID_ARGUMENT;
    }

    executor = entry->second;
    return POLYGLUE_OK;
}

polyglue_status Runtime::close_attachment(polyglue_token token) {
    std::shared_ptr<Attachment> attachment;
    std::vector<std::shared_ptr<Provider>> displaced;
    std::vector<std::shared_ptr<ServiceObserver>> signaled;
    std::list<Notification> released;

    {
        const std::lock_guard lock(stored_mutex);
        const auto status = find_attachment(token, attachment);

        if (status != POLYGLUE_OK) {
            return status;
        }

        attachment->closing = true;
        services.remove_host(*attachment, displaced, signaled, released);
    }

    // Services the attachment hosts release their providers and observations outside the runtime lock.
    displaced.clear();
    released.clear();
    signal(signaled);
    return attachment->drained() ? POLYGLUE_OK : POLYGLUE_DRAIN_PENDING;
}

polyglue_status Runtime::await_attachment(polyglue_token token, std::uint64_t timeout_milliseconds) {
    std::shared_ptr<Attachment> attachment;

    {
        const std::lock_guard lock(stored_mutex);
        const auto status = find_attachment(token, attachment);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (!attachment->closing) {
            return POLYGLUE_INVALID_STATE;
        }
    }

    const auto drained = attachment->context->await([&attachment] { return attachment->drained(); }, std::chrono::milliseconds(timeout_milliseconds));
    return drained ? POLYGLUE_OK : POLYGLUE_DRAIN_PENDING;
}

polyglue_status Runtime::release_attachment(polyglue_token token) {
    std::shared_ptr<Attachment> attachment;

    {
        const std::lock_guard lock(stored_mutex);
        const auto status = find_attachment(token, attachment);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (!attachment->closing) {
            return POLYGLUE_INVALID_STATE;
        }

        if (!attachment->drained()) {
            return POLYGLUE_DRAIN_PENDING;
        }

        attachments.erase(token.ticket);
    }

    const auto context = attachment->context;
    attachment.reset();
    context->retire(context->live_attachments);
    return POLYGLUE_OK;
}

polyglue_status Runtime::await_context(polyglue_token control, std::uint64_t timeout_milliseconds) {
    std::shared_ptr<Context> context;

    {
        const std::lock_guard lock(stored_mutex);
        const auto status = find_context(control, context);

        if (status != POLYGLUE_OK) {
            return status;
        }

        if (!context->closing) {
            return POLYGLUE_INVALID_STATE;
        }
    }

    const auto drained = context->await([&context] { return context->drained(); }, std::chrono::milliseconds(timeout_milliseconds));
    return drained ? POLYGLUE_OK : POLYGLUE_DRAIN_PENDING;
}

polyglue_status Runtime::lease(polyglue_token owner, std::uint32_t flags, polyglue_token& lease) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Provider> provider;
    const auto dynamic = check(owner, TicketKind::service) == POLYGLUE_OK;
    const auto status = dynamic ? find_callable(owner, provider) : find_provider(owner, TicketKind::provider, provider);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (contexts.at(owner.context)->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto token = issue(owner.context, TicketKind::lease);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    stored_tickets.emplace(token.ticket, Ticket{token.context, provider, flags == POLYGLUE_LEASE_ONE_SHOT});
    lease = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::retain(polyglue_token owner, polyglue_token& retained) {
    const std::lock_guard lock(stored_mutex);

    if (check(owner, TicketKind::service) == POLYGLUE_OK) {
        ServiceTicket service;
        const auto status = find_service(owner, service);

        if (status != POLYGLUE_OK) {
            return status;
        }

        const auto token = issue(owner.context, TicketKind::service);

        if (token.ticket == 0) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        service_tickets.emplace(token.ticket, std::move(service));
        retained = token;
        return POLYGLUE_OK;
    }

    std::shared_ptr<Provider> provider;
    const auto status = find_provider(owner, TicketKind::provider, provider);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (contexts.at(owner.context)->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto token = issue(owner.context, TicketKind::provider);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    stored_tickets.emplace(token.ticket, Ticket{token.context, provider});
    retained = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::enter(polyglue_token owner, polyglue_contract_id contract, std::uint32_t table_size, polyglue_provider_call& call) {
    for (;;) {
        std::shared_ptr<Provider> candidate;

        {
            const std::lock_guard lock(stored_mutex);
            const auto status = find_callable(owner, candidate);

            if (status != POLYGLUE_OK) {
                return status;
            }
        }

        // The affinity test is foreign code, so it runs before the runtime lock is taken again.
        const auto* member = candidate->attachment();

        if (member != nullptr && !member->owner->is_current()) {
            return POLYGLUE_WRONG_EXECUTOR;
        }

        const std::lock_guard lock(stored_mutex);
        std::shared_ptr<Provider> provider;
        const auto status = find_callable(owner, provider);

        if (status != POLYGLUE_OK) {
            return status;
        }

        // A dynamic reference can select another provider while the lock is free, and that provider needs its own affinity test.
        if (provider == candidate) {
            return admit(owner, provider, contract, table_size, call);
        }
    }
}

polyglue_status Runtime::admit(polyglue_token owner, const std::shared_ptr<Provider>& provider, polyglue_contract_id contract, std::uint32_t table_size, polyglue_provider_call& call) {
    if (contexts.at(owner.context)->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    // A dynamic reference has no stored ticket. The entry is held by reference because a rehash keeps references valid.
    const auto found = stored_tickets.find(owner.ticket);
    auto* entry = found == stored_tickets.end() ? nullptr : &found->second;
    const auto one_shot = entry != nullptr && entry->one_shot;

    if (one_shot && entry->consumed) {
        return POLYGLUE_INVALID_STATE;
    }

    auto* attachment = provider->attachment();

    if (attachment != nullptr && attachment->closing) {
        return POLYGLUE_CLOSED_ATTACHMENT;
    }

    const auto& descriptor = provider->descriptor();
    const polyglue_abi_header* table = nullptr;
    const auto compatible = select_view(*provider, contract, table_size, table);

    if (compatible != POLYGLUE_OK) {
        return compatible;
    }

    const auto pin = issue(owner.context, TicketKind::invocation);

    if (pin.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    stored_tickets.emplace(pin.ticket, Ticket{pin.context, provider});

    if (one_shot) {
        entry->consumed = true;
    }

    if (attachment != nullptr) {
        attachment->executions.fetch_add(1, std::memory_order_relaxed);
    }

    call = {pin, table, descriptor.cookie};
    return POLYGLUE_OK;
}

// A support check never enters the provider, so it needs no executor and consumes no one-shot lease.
polyglue_status Runtime::supports(polyglue_token owner, polyglue_contract_id contract, std::uint32_t table_size) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Provider> provider;
    const auto status = find_callable(owner, provider);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const polyglue_abi_header* table = nullptr;
    return select_view(*provider, contract, table_size, table);
}

polyglue_status Runtime::select_view(const Provider& provider, polyglue_contract_id contract, std::uint32_t table_size, const polyglue_abi_header*& table) {
    const auto primary = validate_contract(provider, contract, table_size);

    if (primary != POLYGLUE_INCOMPATIBLE_CONTRACT) {
        table = provider.descriptor().table;
        return primary;
    }

    for (const auto& view : provider.views()) {
        if (std::equal(std::begin(contract.digest), std::end(contract.digest), std::begin(view.contract.digest))) {
            table = view.table;
            return view.table->struct_size == table_size ? POLYGLUE_OK : POLYGLUE_INCOMPATIBLE_ABI;
        }
    }

    return POLYGLUE_INCOMPATIBLE_CONTRACT;
}

polyglue_status Runtime::validate_contract(const Provider& provider, polyglue_contract_id contract, std::uint32_t table_size) {
    const auto& descriptor = provider.descriptor();

    if (!std::equal(std::begin(contract.digest), std::end(contract.digest), std::begin(descriptor.contract.digest))) {
        return POLYGLUE_INCOMPATIBLE_CONTRACT;
    }

    if (descriptor.table->struct_size != table_size) {
        return POLYGLUE_INCOMPATIBLE_ABI;
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::retire(polyglue_token token, TicketKind kind) {
    std::shared_ptr<Provider> provider;

    {
        const std::lock_guard lock(stored_mutex);

        if (kind == TicketKind::provider && check(token, TicketKind::service) == POLYGLUE_OK) {
            ServiceTicket service;
            const auto status = find_service(token, service);

            if (status == POLYGLUE_OK) {
                service_tickets.erase(token.ticket);
            }

            return status;
        }

        const auto status = find_provider(token, kind, provider);

        if (status != POLYGLUE_OK) {
            return status;
        }

        stored_tickets.erase(token.ticket);
    }

    auto* attachment = provider->attachment();

    if (kind == TicketKind::invocation && attachment != nullptr) {
        attachment->context->retire(attachment->executions);
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::check(polyglue_token token, TicketKind kind) const {
    if (token.ticket == 0) {
        return POLYGLUE_STALE_HANDLE;
    }

    if (token.origin[0] != stored_origin[0] || token.origin[1] != stored_origin[1]) {
        return POLYGLUE_INVALID_ORIGIN;
    }

    if ((token.ticket & ticket_kind_mask) != static_cast<std::uint64_t>(kind)) {
        return POLYGLUE_WRONG_HANDLE_KIND;
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::find_context(polyglue_token control, std::shared_ptr<Context>& context) const {
    const auto status = check(control, TicketKind::context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = contexts.find(control.context);

    if (control.ticket != control.context || entry == contexts.end()) {
        return POLYGLUE_STALE_HANDLE;
    }

    context = entry->second;
    return POLYGLUE_OK;
}

polyglue_status Runtime::find_attachment(polyglue_token token, std::shared_ptr<Attachment>& attachment) const {
    const auto status = check(token, TicketKind::attachment);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = attachments.find(token.ticket);

    if (entry == attachments.end() || contexts.find(token.context) == contexts.end() || contexts.at(token.context) != entry->second->context) {
        return POLYGLUE_STALE_HANDLE;
    }

    attachment = entry->second;
    return POLYGLUE_OK;
}

polyglue_status Runtime::find_admission(polyglue_token scope, std::shared_ptr<Context>& context) const {
    if (check(scope, TicketKind::context_reference) != POLYGLUE_OK) {
        return find_context(scope, context);
    }

    const auto entry = stored_references.find(scope.ticket);

    if (entry == stored_references.end() || contexts.find(scope.context) == contexts.end() || contexts.at(scope.context) != entry->second) {
        return POLYGLUE_STALE_HANDLE;
    }

    context = entry->second;
    return POLYGLUE_OK;
}

polyglue_status Runtime::find_provider(polyglue_token token, TicketKind kind, std::shared_ptr<Provider>& provider) const {
    const auto status = check(token, kind);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = stored_tickets.find(token.ticket);

    if (entry == stored_tickets.end() || entry->second.context != token.context) {
        return POLYGLUE_STALE_HANDLE;
    }

    provider = entry->second.provider;
    return POLYGLUE_OK;
}

polyglue_token Runtime::issue(std::uint64_t context, TicketKind kind) {
    if (serial == std::numeric_limits<std::uint64_t>::max() >> ticket_kind_bits) {
        return {};
    }

    ++serial;
    const auto ticket = (serial << ticket_kind_bits) | static_cast<std::uint64_t>(kind);
    return {{stored_origin[0], stored_origin[1]}, context, ticket};
}

}  // namespace polyglue
