#include <polyglue/async.h>

#include "abi-boundary.hpp"
#include "async-status.hpp"

namespace polyglue {

// A failed completion keeps its error details as the operation's payload, which the core destroys with the operation.
class AsyncFailure {
   public:
    static void POLYGLUE_CALL destroy(void* details) {
        polyglue_error_details_destroy(static_cast<abi::ErrorDetails*>(details));
    }
};

}  // namespace polyglue

using polyglue::AbiBoundary;
using polyglue::Runtime;
using polyglue::TicketKind;

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_binding_validate(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t tableSize) {
    return AbiBoundary::callRuntime(&Runtime::validateAsyncBinding, control, provider, contract, tableSize);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_prepare(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t tableSize, polyglue_contract_id operationContract, polyglue_async_entry entry, polyglue_async_payload* arguments, polyglue_token* prepared) {
    if (!AbiBoundary::aligned(prepared) || AbiBoundary::overlaps(prepared, sizeof(*prepared), arguments, sizeof(*arguments)) || !AbiBoundary::emptyToken(*prepared)) {
        return polyglue::Status::InvalidArgument;
    }

    if (entry == nullptr || !AbiBoundary::validPayload(arguments)) {
        return polyglue::Status::InvalidDescriptor;
    }

    return AbiBoundary::callRuntime(&Runtime::prepare, control, provider, contract, tableSize, operationContract, entry, *arguments, *prepared);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_start(polyglue_token prepared, polyglue_token* operation) {
    if (!AbiBoundary::emptyTokenOutput(operation)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::start, prepared, nullptr, *operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_start_observing(polyglue_token prepared, polyglue_token cancellation, polyglue_token* operation) {
    if (!AbiBoundary::emptyTokenOutput(operation)) {
        return polyglue::Status::InvalidArgument;
    }

    const polyglue::detail::Token token(cancellation);
    return AbiBoundary::callRuntime(&Runtime::start, prepared, &token, *operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_prepared_release(polyglue_token prepared) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, prepared, TicketKind::prepared);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_cancel(polyglue_token operation) {
    return AbiBoundary::callRuntime(&Runtime::cancel, operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_observe(polyglue_token operation, polyglue_status* terminal) {
    if (!AbiBoundary::aligned(terminal)) {
        return polyglue::Status::InvalidArgument;
    }

    *terminal = polyglue::Status::Ok;
    auto observed = polyglue::Status::Ok;
    const auto status = AbiBoundary::callRuntime(&Runtime::observe, operation, observed);
    *terminal = observed;
    return status;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_watch(polyglue_token operation, polyglue_notification* notification) {
    if (!AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidDescriptor;
    }

    return AbiBoundary::callRuntime(&Runtime::watch, operation, *notification);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_operation_release(polyglue_token operation) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, operation, TicketKind::operation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_complete(polyglue_token completion, polyglue_contract_id operationContract, polyglue_status status, polyglue_async_payload* payload) {
    if (!AbiBoundary::validPayload(payload) || (status != polyglue::Status::Ok && payload->data != nullptr)) {
        return polyglue::Status::InvalidDescriptor;
    }

    if (!polyglue::AsyncStatus::validOutcome(status)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::complete, completion, operationContract, static_cast<polyglue::Status>(status), *payload);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_fail(polyglue_token completion, polyglue_contract_id operationContract, polyglue_error_details* details) {
    polyglue::abi::AsyncPayload payload{details, polyglue::AsyncFailure::destroy};

    if (details == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_error_details_code(details);

    if (status == polyglue::Status::Ok || !polyglue::AsyncStatus::validOutcome(status)) {
        polyglue::AsyncFailure::destroy(details);
        return polyglue::Status::InvalidArgument;
    }

    const auto completed = AbiBoundary::callRuntime(&Runtime::complete, completion, operationContract, static_cast<polyglue::Status>(status), payload);

    if (payload.data != nullptr) {
        polyglue::AsyncFailure::destroy(payload.data);
    }

    return completed;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_completion_retain(polyglue_token completion, polyglue_token* retained) {
    if (!AbiBoundary::aligned(retained) || !AbiBoundary::emptyToken(*retained)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::retainCompletion, completion, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_completion_release(polyglue_token completion) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, completion, TicketKind::completion);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_cancelled(polyglue_token execution, std::uint8_t* cancelled) {
    if (!AbiBoundary::aligned(cancelled)) {
        return polyglue::Status::InvalidArgument;
    }

    *cancelled = 0;
    return AbiBoundary::callRuntime(&Runtime::executionCancelled, execution, *cancelled);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_end(polyglue_token execution) {
    return AbiBoundary::callRuntime(&Runtime::executionEnd, execution);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_watch(polyglue_token execution, polyglue_notification* notification) {
    if (!AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidDescriptor;
    }

    return AbiBoundary::callRuntime(&Runtime::watchExecution, execution, *notification);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_execution_release(polyglue_token execution) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, execution, TicketKind::execution);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_delivery_claim(polyglue_token operation, polyglue_contract_id operationContract, polyglue_async_delivery* delivery) {
    if (!AbiBoundary::aligned(delivery) || !AbiBoundary::emptyToken(delivery->owner) || delivery->data != nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    *delivery = {};
    return AbiBoundary::callRuntime(&Runtime::claimDelivery, operation, operationContract, *delivery);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_delivery_commit(polyglue_token delivery, polyglue_status materialized) {
    if (!polyglue::AsyncStatus::validOutcome(materialized)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::commitDelivery, delivery, static_cast<polyglue::Status>(materialized));
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_delivery_release(polyglue_token delivery) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, delivery, TicketKind::delivery);
}
