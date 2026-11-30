#include "runtime.hpp"
#include "value-buffer.hpp"
#include "value-validation.hpp"

namespace polyglue {

polyglue_status Runtime::capture_value(polyglue_token scope, polyglue_value_kind kind, std::uint64_t size, ValueCapture capture, const void* input, polyglue_token& owner) {
    std::shared_ptr<Provider> invocation;
    std::shared_ptr<AsyncOperation> delivery;
    std::shared_ptr<ValueBuffer> value;
    polyglue_token token{};

    {
        const std::lock_guard lock(stored_mutex);
        std::shared_ptr<Context> context;

        if (scope.ticket == scope.context) {
            const auto status = find_context(scope, context);

            if (status != POLYGLUE_OK) {
                return status;
            }

            if (context->closing) {
                return POLYGLUE_CLOSED_CONTEXT;
            }
        } else if (check(scope, TicketKind::delivery) == POLYGLUE_OK) {
            const auto status = find_async(scope, TicketKind::delivery, delivery);

            if (status != POLYGLUE_OK) {
                return status;
            }

            if (delivery->stop_requested()) {
                return POLYGLUE_CANCELLED;
            }

            if (delivery->terminal || delivery->canonical != POLYGLUE_OK) {
                return POLYGLUE_INVALID_STATE;
            }

            context = delivery->context;
        } else {
            const auto status = find_provider(scope, TicketKind::invocation, invocation);

            if (status != POLYGLUE_OK) {
                return status;
            }

            context = contexts.at(scope.context);
        }

        token = issue(scope.context, TicketKind::value);

        if (token.ticket == 0) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        value = std::make_shared<ValueBuffer>(context, kind);
    }

    const auto captured = capture(input, value->allocate(size));

    if (captured != POLYGLUE_OK) {
        return captured;
    }

    const auto validated = validate_value_payload(kind, value->view());

    if (validated != POLYGLUE_OK) {
        return validated;
    }

    {
        const std::lock_guard lock(stored_mutex);
        value_tickets.emplace(token.ticket, ValueTicket{token.context, value});
    }

    owner = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::read_value(polyglue_token owner, polyglue_value_kind kind, polyglue_value_reader reader, void* cookie) {
    std::shared_ptr<ValueBuffer> value;

    {
        const std::lock_guard lock(stored_mutex);
        const auto status = find_value(owner, value);

        if (status != POLYGLUE_OK) {
            return status;
        }
    }

    if (value->kind() != kind) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    return reader(cookie, value->view());
}

polyglue_status Runtime::release_value(polyglue_token owner) {
    std::shared_ptr<ValueBuffer> value;

    {
        const std::lock_guard lock(stored_mutex);
        const auto status = find_value(owner, value);

        if (status != POLYGLUE_OK) {
            return status;
        }

        value_tickets.erase(owner.ticket);
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::find_value(polyglue_token owner, std::shared_ptr<ValueBuffer>& value) const {
    const auto status = check(owner, TicketKind::value);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = value_tickets.find(owner.ticket);

    if (entry == value_tickets.end() || entry->second.context != owner.context) {
        return POLYGLUE_STALE_HANDLE;
    }

    value = entry->second.value;
    return POLYGLUE_OK;
}

}  // namespace polyglue
