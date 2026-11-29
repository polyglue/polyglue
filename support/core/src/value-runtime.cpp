#include "runtime.hpp"
#include "value-buffer.hpp"
#include "value-validation.hpp"

namespace polyglue {

pg_status Runtime::capture_value(pg_token scope, pg_value_kind kind, std::uint64_t size, ValueCapture capture, const void* input, pg_token& owner) {
    std::shared_ptr<Provider> invocation;
    std::shared_ptr<AsyncOperation> delivery;
    std::shared_ptr<ValueBuffer> value;
    pg_token token{};

    {
        const std::lock_guard lock(mutex_);
        std::shared_ptr<Context> context;

        if (scope.ticket == scope.context) {
            const auto status = find_context(scope, context);

            if (status != PG_OK) {
                return status;
            }

            if (context->closing) {
                return PG_CLOSED_CONTEXT;
            }
        } else if (check(scope, TicketKind::delivery) == PG_OK) {
            const auto status = find_async(scope, TicketKind::delivery, delivery);

            if (status != PG_OK) {
                return status;
            }

            if (delivery->stop_requested()) {
                return PG_CANCELLED;
            }

            if (delivery->terminal || delivery->canonical != PG_OK) {
                return PG_INVALID_STATE;
            }

            context = delivery->context;
        } else {
            const auto status = find_provider(scope, TicketKind::invocation, invocation);

            if (status != PG_OK) {
                return status;
            }

            context = contexts_.at(scope.context);
        }

        token = issue(scope.context, TicketKind::value);

        if (token.ticket == 0) {
            return PG_RESOURCE_EXHAUSTED;
        }

        value = std::make_shared<ValueBuffer>(context, kind);
    }

    const auto captured = capture(input, value->allocate(size));

    if (captured != PG_OK) {
        return captured;
    }

    const auto validated = validate_value_payload(kind, value->view());

    if (validated != PG_OK) {
        return validated;
    }

    {
        const std::lock_guard lock(mutex_);
        value_tickets_.emplace(token.ticket, ValueTicket{token.context, value});
    }

    owner = token;
    return PG_OK;
}

pg_status Runtime::read_value(pg_token owner, pg_value_kind kind, pg_value_reader reader, void* cookie) {
    std::shared_ptr<ValueBuffer> value;

    {
        const std::lock_guard lock(mutex_);
        const auto status = find_value(owner, value);

        if (status != PG_OK) {
            return status;
        }
    }

    if (value->kind() != kind) {
        return PG_INVALID_DESCRIPTOR;
    }

    return reader(cookie, value->view());
}

pg_status Runtime::release_value(pg_token owner) {
    std::shared_ptr<ValueBuffer> value;

    {
        const std::lock_guard lock(mutex_);
        const auto status = find_value(owner, value);

        if (status != PG_OK) {
            return status;
        }

        value_tickets_.erase(owner.ticket);
    }

    return PG_OK;
}

pg_status Runtime::find_value(pg_token owner, std::shared_ptr<ValueBuffer>& value) const {
    const auto status = check(owner, TicketKind::value);

    if (status != PG_OK) {
        return status;
    }

    const auto entry = value_tickets_.find(owner.ticket);

    if (entry == value_tickets_.end() || entry->second.context != owner.context) {
        return PG_STALE_HANDLE;
    }

    value = entry->second.value;
    return PG_OK;
}

}  // namespace polyglue
