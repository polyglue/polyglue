#include "runtime.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <random>
#include <utility>

namespace polyglue {
namespace {

constexpr auto ticket_kind_bits = 4;
constexpr auto ticket_kind_mask = (std::uint64_t{1} << ticket_kind_bits) - 1;

std::array<std::uint64_t, 2> new_origin() {
    std::random_device source;
    std::uniform_int_distribution<std::uint64_t> draw;
    return {draw(source), draw(source)};
}

}  // namespace

Runtime::Runtime() : origin_(new_origin()) {}

Runtime& Runtime::instance() {
    static Runtime runtime;
    return runtime;
}

pg_status Runtime::open(pg_token& control) {
    const std::lock_guard lock(mutex_);
    auto token = issue(0, TicketKind::context);

    if (token.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    token.context = token.ticket;
    contexts_.emplace(token.context, std::make_shared<Context>());
    control = token;
    return PG_OK;
}

pg_status Runtime::release_context(pg_token control) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Context> context;
    const auto status = find_context(control, context);

    if (status != PG_OK) {
        return status;
    }

    if (!context->closing) {
        return PG_INVALID_STATE;
    }

    if (!context->drained()) {
        return PG_DRAIN_PENDING;
    }

    contexts_.erase(control.context);
    return PG_OK;
}

pg_status Runtime::create(pg_token scope, const pg_provider_descriptor& descriptor, pg_token& owner) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Context> context;
    const auto status = find_admission(scope, context);

    if (status != PG_OK) {
        return status;
    }

    if (context->closing) {
        return PG_CLOSED_CONTEXT;
    }

    const auto token = issue(scope.context, TicketKind::provider);

    if (token.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    auto provider = std::make_shared<Provider>(context, descriptor);
    tickets_.emplace(token.ticket, Ticket{token.context, provider});
    provider->accept();
    owner = token;
    return PG_OK;
}

pg_status Runtime::reference_context(pg_token ticket, pg_token& reference) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Context> context;
    std::shared_ptr<Provider> provider;
    auto status = find_admission(ticket, context);

    if (status == PG_WRONG_HANDLE_KIND) {
        status = find_provider(ticket, TicketKind::provider, provider);
        context = status == PG_OK ? contexts_.at(ticket.context) : nullptr;
    }

    if (status != PG_OK) {
        return status;
    }

    if (context->closing) {
        return PG_CLOSED_CONTEXT;
    }

    const auto token = issue(ticket.context, TicketKind::context_reference);

    if (token.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    references_.emplace(token.ticket, context);
    context->live_references.fetch_add(1, std::memory_order_relaxed);
    reference = token;
    return PG_OK;
}

pg_status Runtime::release_reference(pg_token reference) {
    const std::lock_guard lock(mutex_);
    const auto status = check(reference, TicketKind::context_reference);

    if (status != PG_OK) {
        return status;
    }

    const auto entry = references_.find(reference.ticket);

    if (entry == references_.end() || contexts_.find(reference.context) == contexts_.end() || contexts_.at(reference.context) != entry->second) {
        return PG_STALE_HANDLE;
    }

    entry->second->live_references.fetch_sub(1, std::memory_order_release);
    references_.erase(entry);
    return PG_OK;
}

pg_status Runtime::retain(pg_token owner, pg_token& retained) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Provider> provider;
    const auto status = find_provider(owner, TicketKind::provider, provider);

    if (status != PG_OK) {
        return status;
    }

    if (contexts_.at(owner.context)->closing) {
        return PG_CLOSED_CONTEXT;
    }

    const auto token = issue(owner.context, TicketKind::provider);

    if (token.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    tickets_.emplace(token.ticket, Ticket{token.context, provider});
    retained = token;
    return PG_OK;
}

pg_status Runtime::enter(pg_token owner, pg_contract_id contract, std::uint32_t table_size, pg_provider_call& call) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Provider> provider;
    const auto status = find_provider(owner, TicketKind::provider, provider);

    if (status != PG_OK) {
        return status;
    }

    if (contexts_.at(owner.context)->closing) {
        return PG_CLOSED_CONTEXT;
    }

    const auto& descriptor = provider->descriptor();

    const auto compatible = validate_contract(*provider, contract, table_size);

    if (compatible != PG_OK) {
        return compatible;
    }

    const auto pin = issue(owner.context, TicketKind::invocation);

    if (pin.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    tickets_.emplace(pin.ticket, Ticket{pin.context, provider});
    call = {pin, descriptor.table, descriptor.cookie};
    return PG_OK;
}

pg_status Runtime::validate_contract(const Provider& provider, pg_contract_id contract, std::uint32_t table_size) {
    const auto& descriptor = provider.descriptor();

    if (!std::equal(std::begin(contract.digest), std::end(contract.digest), std::begin(descriptor.contract.digest))) {
        return PG_INCOMPATIBLE_CONTRACT;
    }

    if (descriptor.table->struct_size != table_size) {
        return PG_INCOMPATIBLE_ABI;
    }

    return PG_OK;
}

pg_status Runtime::retire(pg_token token, TicketKind kind) {
    std::shared_ptr<Provider> provider;

    {
        const std::lock_guard lock(mutex_);
        const auto status = find_provider(token, kind, provider);

        if (status != PG_OK) {
            return status;
        }

        tickets_.erase(token.ticket);
    }

    return PG_OK;
}

pg_status Runtime::check(pg_token token, TicketKind kind) const {
    if (token.ticket == 0) {
        return PG_STALE_HANDLE;
    }

    if (token.origin[0] != origin_[0] || token.origin[1] != origin_[1]) {
        return PG_INVALID_ORIGIN;
    }

    if ((token.ticket & ticket_kind_mask) != static_cast<std::uint64_t>(kind)) {
        return PG_WRONG_HANDLE_KIND;
    }

    return PG_OK;
}

pg_status Runtime::find_context(pg_token control, std::shared_ptr<Context>& context) const {
    const auto status = check(control, TicketKind::context);

    if (status != PG_OK) {
        return status;
    }

    const auto entry = contexts_.find(control.context);

    if (control.ticket != control.context || entry == contexts_.end()) {
        return PG_STALE_HANDLE;
    }

    context = entry->second;
    return PG_OK;
}

pg_status Runtime::find_admission(pg_token scope, std::shared_ptr<Context>& context) const {
    if (check(scope, TicketKind::context_reference) != PG_OK) {
        return find_context(scope, context);
    }

    const auto entry = references_.find(scope.ticket);

    if (entry == references_.end() || contexts_.find(scope.context) == contexts_.end() || contexts_.at(scope.context) != entry->second) {
        return PG_STALE_HANDLE;
    }

    context = entry->second;
    return PG_OK;
}

pg_status Runtime::find_provider(pg_token token, TicketKind kind, std::shared_ptr<Provider>& provider) const {
    const auto status = check(token, kind);

    if (status != PG_OK) {
        return status;
    }

    const auto entry = tickets_.find(token.ticket);

    if (entry == tickets_.end() || entry->second.context != token.context) {
        return PG_STALE_HANDLE;
    }

    provider = entry->second.provider;
    return PG_OK;
}

pg_token Runtime::issue(std::uint64_t context, TicketKind kind) {
    if (serial_ == std::numeric_limits<std::uint64_t>::max() >> ticket_kind_bits) {
        return {};
    }

    ++serial_;
    const auto ticket = (serial_ << ticket_kind_bits) | static_cast<std::uint64_t>(kind);
    return {{origin_[0], origin_[1]}, context, ticket};
}

}  // namespace polyglue
