#include <cstring>

#include "runtime.hpp"
#include "value-buffer.hpp"

namespace polyglue {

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

// Owns the memory a C value borrows from until its owner is released. The memory is destroyed outside the runtime lock.
Status Runtime::keepValue(detail::Token scope, abi::Payload& memory, detail::Token& owner) {
    std::shared_ptr<ValueBuffer> value;
    const std::lock_guard lock(storedMutex);

    // Any ticket of the context is a scope, because the context keeps the memory.
    const auto status = check(scope, static_cast<TicketKind>(scope.ticket & ticketKindMask));

    if (status != Status::Ok) {
        return status;
    }

    const auto context = contexts.find(scope.context);

    if (context == contexts.end()) {
        return Status::StaleHandle;
    }

    const auto token = issue(scope.context, TicketKind::value);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    value = std::make_shared<ValueBuffer>(context->second);

    if (!value->counted() || !value->reserve(memory.size)) {
        return Status::ResourceExhausted;
    }

    valueTickets.emplace(token.ticket, ValueTicket{token.context, value});
    value->adopt(memory);
    owner = token;
    return Status::Ok;
}

Status Runtime::locateSides(detail::Token token, ValueSides*& sides) {
    for (const auto kind : {TicketKind::operation, TicketKind::completion}) {
        std::shared_ptr<AsyncOperation> operation;

        if (check(token, kind) == Status::Ok) {
            const auto status = findAsync(token, kind, operation);
            sides = status == Status::Ok ? &operation->sides : nullptr;
            return status;
        }
    }

    for (const auto kind : {TicketKind::streamSource, TicketKind::streamProducer, TicketKind::streamSubscription}) {
        const StreamTicket* ticket = nullptr;

        if (check(token, kind) == Status::Ok) {
            const auto status = findStreamTicket(token, kind, ticket);
            sides = status == Status::Ok ? &ticket->stream->sides : nullptr;
            return status;
        }
    }

    return Status::WrongHandleKind;
}

Status Runtime::bindType(detail::Token token, std::uint32_t side, const abi::ValueType* type) {
    const std::lock_guard lock(storedMutex);
    ValueSides* sides = nullptr;
    const auto status = locateSides(token, sides);

    if (status != Status::Ok) {
        return status;
    }

    auto*& bound = sides->at(side);

    if (bound != nullptr && std::memcmp(bound->contract.digest, type->contract.digest, sizeof(type->contract.digest)) != 0) {
        return Status::IncompatibleContract;
    }

    bound = type;
    return Status::Ok;
}

Status Runtime::typeOf(detail::Token token, std::uint32_t side, const abi::ValueType*& type) {
    const std::lock_guard lock(storedMutex);
    ValueSides* sides = nullptr;
    const auto status = locateSides(token, sides);

    if (status == Status::Ok) {
        type = sides->at(side);
    }

    return status;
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
