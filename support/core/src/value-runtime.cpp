#include "runtime.hpp"
#include "value-buffer.hpp"
#include "value-validation.hpp"

namespace polyglue {

Status Runtime::captureValue(detail::Token scope, abi::ValueKind kind, std::uint64_t size, ValueCapture capture, const void* input, detail::Token& owner) {
    std::shared_ptr<Provider> invocation;
    std::shared_ptr<AsyncOperation> delivery;
    std::shared_ptr<ValueBuffer> value;
    detail::Token token{};

    {
        const std::lock_guard lock(storedMutex);
        std::shared_ptr<Context> context;

        if (scope.ticket == scope.context) {
            const auto status = findContext(scope, context);

            if (status != Status::Ok) {
                return status;
            }

            if (context->closing) {
                return Status::ClosedContext;
            }
        } else if (check(scope, TicketKind::delivery) == Status::Ok) {
            const auto status = findAsync(scope, TicketKind::delivery, delivery);

            if (status != Status::Ok) {
                return status;
            }

            if (delivery->stop_requested()) {
                return Status::Cancelled;
            }

            if (delivery->terminal || delivery->canonical != Status::Ok) {
                return Status::InvalidState;
            }

            context = delivery->context;
        } else {
            const auto status = findProvider(scope, TicketKind::invocation, invocation);

            if (status != Status::Ok) {
                return status;
            }

            context = contexts.at(scope.context);
        }

        token = issue(scope.context, TicketKind::value);

        if (token.ticket == 0) {
            return Status::ResourceExhausted;
        }

        value = std::make_shared<ValueBuffer>(context, kind);

        if (!value->counted() || !value->reserve(size)) {
            return Status::ResourceExhausted;
        }
    }

    const auto captured = capture(input, value->allocate(size));

    if (captured != Status::Ok) {
        return captured;
    }

    const auto validated = ValueValidation::validatePayload(kind, value->view());

    if (validated != Status::Ok) {
        return validated;
    }

    {
        const std::lock_guard lock(storedMutex);
        valueTickets.emplace(token.ticket, ValueTicket{token.context, value});
    }

    owner = token;
    return Status::Ok;
}

Status Runtime::readValue(detail::Token owner, abi::ValueKind kind, abi::ValueReader reader, void* cookie) {
    std::shared_ptr<ValueBuffer> value;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findValue(owner, value);

        if (status != Status::Ok) {
            return status;
        }
    }

    if (value->kind() != kind) {
        return Status::InvalidDescriptor;
    }

    return static_cast<Status>(reader(cookie, value->view()));
}

Status Runtime::releaseValue(detail::Token owner) {
    std::shared_ptr<ValueBuffer> value;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findValue(owner, value);

        if (status != Status::Ok) {
            return status;
        }

        valueTickets.erase(owner.ticket);
    }

    return Status::Ok;
}

Status Runtime::findValue(detail::Token owner, std::shared_ptr<ValueBuffer>& value) const {
    const auto status = check(owner, TicketKind::value);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = valueTickets.find(owner.ticket);

    if (entry == valueTickets.end() || entry->second.context != owner.context) {
        return Status::StaleHandle;
    }

    value = entry->second.value;
    return Status::Ok;
}

}  // namespace polyglue
