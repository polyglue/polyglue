#include <polyglue/async.h>

#include "abi-helpers.hpp"
#include "async-status.hpp"

using polyglue::Runtime;
using polyglue::TicketKind;
using polyglue::abi::aligned;
using polyglue::abi::callRuntime;
using polyglue::abi::emptyTokenOutput;
using polyglue::abi::overlaps;
using polyglue::abi::validNotification;

namespace {

bool empty(const polyglue_token& token) noexcept {
    return token.origin[0] == 0 && token.origin[1] == 0 && token.context == 0 && token.ticket == 0;
}

bool validPayload(const polyglue_async_payload* payload) noexcept {
    return aligned(payload) && ((payload->data == nullptr) == (payload->destroy == nullptr));
}

}  // namespace

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_binding_validate(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t tableSize) {
    return callRuntime(&Runtime::validateAsyncBinding, control, provider, contract, tableSize);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_prepare(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t tableSize, polyglue_contract_id operationContract, polyglue_async_entry entry, polyglue_async_payload* arguments, polyglue_token* prepared) {
    if (!aligned(prepared) || overlaps(prepared, sizeof(*prepared), arguments, sizeof(*arguments)) || !empty(*prepared)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (entry == nullptr || !validPayload(arguments)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    return callRuntime(&Runtime::prepare, control, provider, contract, tableSize, operationContract, entry, *arguments, *prepared);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_start(polyglue_token prepared, polyglue_token* operation) {
    if (!emptyTokenOutput(operation)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::start, prepared, nullptr, *operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_start_observing(polyglue_token prepared, polyglue_token cancellation, polyglue_token* operation) {
    if (!emptyTokenOutput(operation)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::start, prepared, &cancellation, *operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_prepared_release(polyglue_token prepared) {
    return callRuntime(&Runtime::asyncRelease, prepared, TicketKind::prepared);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_cancel(polyglue_token operation) {
    return callRuntime(&Runtime::cancel, operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_observe(polyglue_token operation, polyglue_status* terminal) {
    if (!aligned(terminal)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *terminal = 0;
    return callRuntime(&Runtime::observe, operation, *terminal);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_watch(polyglue_token operation, polyglue_notification* notification) {
    if (!validNotification(notification)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    return callRuntime(&Runtime::watch, operation, *notification);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_operation_release(polyglue_token operation) {
    return callRuntime(&Runtime::asyncRelease, operation, TicketKind::operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_complete(polyglue_token completion, polyglue_contract_id operationContract, polyglue_status status, polyglue_async_payload* payload) {
    if (!validPayload(payload) || (status != POLYGLUE_OK && payload->data != nullptr)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    if (!polyglue::validAsyncOutcome(status)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::complete, completion, operationContract, status, *payload);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_completion_retain(polyglue_token completion, polyglue_token* retained) {
    if (!aligned(retained) || !empty(*retained)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::retainCompletion, completion, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_completion_release(polyglue_token completion) {
    return callRuntime(&Runtime::asyncRelease, completion, TicketKind::completion);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_cancelled(polyglue_token execution, std::uint8_t* cancelled) {
    if (!aligned(cancelled)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *cancelled = 0;
    return callRuntime(&Runtime::executionCancelled, execution, *cancelled);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_end(polyglue_token execution) {
    return callRuntime(&Runtime::executionEnd, execution);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_release(polyglue_token execution) {
    return callRuntime(&Runtime::asyncRelease, execution, TicketKind::execution);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_delivery_claim(polyglue_token operation, polyglue_contract_id operationContract, polyglue_async_delivery* delivery) {
    if (!aligned(delivery) || !empty(delivery->owner) || delivery->data != nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *delivery = {};
    return callRuntime(&Runtime::claimDelivery, operation, operationContract, *delivery);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_delivery_commit(polyglue_token delivery, polyglue_status materialized) {
    if (!polyglue::validAsyncOutcome(materialized)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::commitDelivery, delivery, materialized);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_delivery_release(polyglue_token delivery) {
    return callRuntime(&Runtime::asyncRelease, delivery, TicketKind::delivery);
}
