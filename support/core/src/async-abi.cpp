#include <polyglue/async.h>

#include "abi-helpers.hpp"
#include "async-status.hpp"

using polyglue::Runtime;
using polyglue::TicketKind;
using polyglue::abi::aligned;
using polyglue::abi::call_runtime;
using polyglue::abi::empty_token_output;
using polyglue::abi::overlaps;
using polyglue::abi::valid_notification;

namespace {

bool empty(const polyglue_token& token) noexcept {
    return token.origin[0] == 0 && token.origin[1] == 0 && token.context == 0 && token.ticket == 0;
}

bool valid_payload(const polyglue_async_payload* payload) noexcept {
    return aligned(payload) && ((payload->data == nullptr) == (payload->destroy == nullptr));
}

}  // namespace

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_binding_validate(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t table_size) {
    return call_runtime(&Runtime::validate_async_binding, control, provider, contract, table_size);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_prepare(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t table_size, polyglue_contract_id operation_contract, polyglue_async_entry entry, polyglue_async_payload* arguments, polyglue_token* prepared) {
    if (!aligned(prepared) || overlaps(prepared, sizeof(*prepared), arguments, sizeof(*arguments)) || !empty(*prepared)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (entry == nullptr || !valid_payload(arguments)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    return call_runtime(&Runtime::prepare, control, provider, contract, table_size, operation_contract, entry, *arguments, *prepared);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_start(polyglue_token prepared, polyglue_token* operation) {
    if (!empty_token_output(operation)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::start, prepared, nullptr, *operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_start_observing(polyglue_token prepared, polyglue_token cancellation, polyglue_token* operation) {
    if (!empty_token_output(operation)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::start, prepared, &cancellation, *operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_prepared_release(polyglue_token prepared) {
    return call_runtime(&Runtime::async_release, prepared, TicketKind::prepared);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_cancel(polyglue_token operation) {
    return call_runtime(&Runtime::cancel, operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_observe(polyglue_token operation, polyglue_status* terminal) {
    if (!aligned(terminal)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *terminal = 0;
    return call_runtime(&Runtime::observe, operation, *terminal);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_watch(polyglue_token operation, polyglue_notification* notification) {
    if (!valid_notification(notification)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    return call_runtime(&Runtime::watch, operation, *notification);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_operation_release(polyglue_token operation) {
    return call_runtime(&Runtime::async_release, operation, TicketKind::operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_complete(polyglue_token completion, polyglue_contract_id operation_contract, polyglue_status status, polyglue_async_payload* payload) {
    if (!valid_payload(payload) || (status != POLYGLUE_OK && payload->data != nullptr)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    if (!polyglue::valid_async_outcome(status)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::complete, completion, operation_contract, status, *payload);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_completion_retain(polyglue_token completion, polyglue_token* retained) {
    if (!aligned(retained) || !empty(*retained)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::retain_completion, completion, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_completion_release(polyglue_token completion) {
    return call_runtime(&Runtime::async_release, completion, TicketKind::completion);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_cancelled(polyglue_token execution, std::uint8_t* cancelled) {
    if (!aligned(cancelled)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *cancelled = 0;
    return call_runtime(&Runtime::execution_cancelled, execution, *cancelled);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_end(polyglue_token execution) {
    return call_runtime(&Runtime::execution_end, execution);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_release(polyglue_token execution) {
    return call_runtime(&Runtime::async_release, execution, TicketKind::execution);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_delivery_claim(polyglue_token operation, polyglue_contract_id operation_contract, polyglue_async_delivery* delivery) {
    if (!aligned(delivery) || !empty(delivery->owner) || delivery->data != nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *delivery = {};
    return call_runtime(&Runtime::claim_delivery, operation, operation_contract, *delivery);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_delivery_commit(polyglue_token delivery, polyglue_status materialized) {
    if (!polyglue::valid_async_outcome(materialized)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::commit_delivery, delivery, materialized);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_delivery_release(polyglue_token delivery) {
    return call_runtime(&Runtime::async_release, delivery, TicketKind::delivery);
}
