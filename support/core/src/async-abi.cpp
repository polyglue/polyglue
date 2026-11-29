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

bool empty(const pg_token& token) noexcept {
    return token.origin[0] == 0 && token.origin[1] == 0 && token.context == 0 && token.ticket == 0;
}

bool valid_payload(const pg_async_payload* payload) noexcept {
    return aligned(payload) && ((payload->data == nullptr) == (payload->destroy == nullptr));
}

}  // namespace

extern "C" pg_status PG_CALL pg_async_binding_validate(pg_token control, pg_token provider, pg_contract_id contract, std::uint32_t table_size) {
    return call_runtime(&Runtime::validate_async_binding, control, provider, contract, table_size);
}

extern "C" pg_status PG_CALL pg_async_prepare(pg_token control, pg_token provider, pg_contract_id contract, std::uint32_t table_size, pg_contract_id operation_contract, pg_async_entry entry, pg_async_payload* arguments, pg_token* prepared) {
    if (!aligned(prepared) || overlaps(prepared, sizeof(*prepared), arguments, sizeof(*arguments)) || !empty(*prepared)) {
        return PG_INVALID_ARGUMENT;
    }

    if (entry == nullptr || !valid_payload(arguments)) {
        return PG_INVALID_DESCRIPTOR;
    }

    return call_runtime(&Runtime::prepare, control, provider, contract, table_size, operation_contract, entry, *arguments, *prepared);
}

extern "C" pg_status PG_CALL pg_async_start(pg_token prepared, pg_token* operation) {
    if (!empty_token_output(operation)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::start, prepared, nullptr, *operation);
}

extern "C" pg_status PG_CALL pg_async_start_observing(pg_token prepared, pg_token cancellation, pg_token* operation) {
    if (!empty_token_output(operation)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::start, prepared, &cancellation, *operation);
}

extern "C" pg_status PG_CALL pg_async_prepared_release(pg_token prepared) {
    return call_runtime(&Runtime::async_release, prepared, TicketKind::prepared);
}

extern "C" pg_status PG_CALL pg_async_cancel(pg_token operation) {
    return call_runtime(&Runtime::cancel, operation);
}

extern "C" pg_status PG_CALL pg_async_observe(pg_token operation, pg_status* terminal) {
    if (!aligned(terminal)) {
        return PG_INVALID_ARGUMENT;
    }

    *terminal = 0;
    return call_runtime(&Runtime::observe, operation, *terminal);
}

extern "C" pg_status PG_CALL pg_async_watch(pg_token operation, pg_notification* notification) {
    if (!valid_notification(notification)) {
        return PG_INVALID_DESCRIPTOR;
    }

    return call_runtime(&Runtime::watch, operation, *notification);
}

extern "C" pg_status PG_CALL pg_async_operation_release(pg_token operation) {
    return call_runtime(&Runtime::async_release, operation, TicketKind::operation);
}

extern "C" pg_status PG_CALL pg_async_complete(pg_token completion, pg_contract_id operation_contract, pg_status status, pg_async_payload* payload) {
    if (!valid_payload(payload) || (status != PG_OK && payload->data != nullptr)) {
        return PG_INVALID_DESCRIPTOR;
    }

    if (!polyglue::valid_async_outcome(status)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::complete, completion, operation_contract, status, *payload);
}

extern "C" pg_status PG_CALL pg_async_completion_retain(pg_token completion, pg_token* retained) {
    if (!aligned(retained) || !empty(*retained)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::retain_completion, completion, *retained);
}

extern "C" pg_status PG_CALL pg_async_completion_release(pg_token completion) {
    return call_runtime(&Runtime::async_release, completion, TicketKind::completion);
}

extern "C" pg_status PG_CALL pg_async_execution_cancelled(pg_token execution, std::uint8_t* cancelled) {
    if (!aligned(cancelled)) {
        return PG_INVALID_ARGUMENT;
    }

    *cancelled = 0;
    return call_runtime(&Runtime::execution_cancelled, execution, *cancelled);
}

extern "C" pg_status PG_CALL pg_async_execution_end(pg_token execution) {
    return call_runtime(&Runtime::execution_end, execution);
}

extern "C" pg_status PG_CALL pg_async_execution_release(pg_token execution) {
    return call_runtime(&Runtime::async_release, execution, TicketKind::execution);
}

extern "C" pg_status PG_CALL pg_async_delivery_claim(pg_token operation, pg_contract_id operation_contract, pg_async_delivery* delivery) {
    if (!aligned(delivery) || !empty(delivery->owner) || delivery->data != nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    *delivery = {};
    return call_runtime(&Runtime::claim_delivery, operation, operation_contract, *delivery);
}

extern "C" pg_status PG_CALL pg_async_delivery_commit(pg_token delivery, pg_status materialized) {
    if (!polyglue::valid_async_outcome(materialized)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::commit_delivery, delivery, materialized);
}

extern "C" pg_status PG_CALL pg_async_delivery_release(pg_token delivery) {
    return call_runtime(&Runtime::async_release, delivery, TicketKind::delivery);
}
