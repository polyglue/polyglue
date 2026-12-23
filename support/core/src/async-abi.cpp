#include <polyglue/async.h>

#include "abi-boundary.hpp"
#include "async-status.hpp"
#include "core-functions.hpp"
#include "failure-details.hpp"

using polyglue::AbiBoundary;
using polyglue::Runtime;
using polyglue::TicketKind;

polyglue::abi::Status polyglue::CoreFunctions::asyncBindingValidate(polyglue::abi::Token control, polyglue::abi::Token provider, polyglue::abi::ContractId contract, std::uint32_t tableSize) {
    return AbiBoundary::callRuntime(&Runtime::validateAsyncBinding, control, provider, contract, tableSize);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncPrepare(polyglue::abi::Token control, polyglue::abi::Token provider, polyglue::abi::ContractId contract, std::uint32_t tableSize, polyglue::abi::ContractId operationContract, polyglue::abi::AsyncEntry entry, polyglue::abi::AsyncPayload* arguments, polyglue::abi::Token* prepared) {
    if (!AbiBoundary::aligned(prepared) || AbiBoundary::overlaps(prepared, sizeof(*prepared), arguments, sizeof(*arguments)) || !AbiBoundary::emptyToken(*prepared)) {
        return polyglue::Status::InvalidArgument;
    }

    if (entry == nullptr || !AbiBoundary::validPayload(arguments)) {
        return polyglue::Status::InvalidDescriptor;
    }

    return AbiBoundary::callRuntime(&Runtime::prepare, control, provider, contract, tableSize, operationContract, entry, *arguments, *prepared);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncStart(polyglue::abi::Token prepared, polyglue::abi::Token* operation) {
    if (!AbiBoundary::emptyTokenOutput(operation)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::start, prepared, nullptr, *operation);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncStartObserving(polyglue::abi::Token prepared, polyglue::abi::Token cancellation, polyglue::abi::Token* operation) {
    if (!AbiBoundary::emptyTokenOutput(operation)) {
        return polyglue::Status::InvalidArgument;
    }

    const polyglue::detail::Token token(cancellation);
    return AbiBoundary::callRuntime(&Runtime::start, prepared, &token, *operation);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncPreparedRelease(polyglue::abi::Token prepared) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, prepared, TicketKind::prepared);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncCancel(polyglue::abi::Token operation) {
    return AbiBoundary::callRuntime(&Runtime::cancel, operation);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncObserve(polyglue::abi::Token operation, polyglue::abi::Status* terminal) {
    if (!AbiBoundary::aligned(terminal)) {
        return polyglue::Status::InvalidArgument;
    }

    *terminal = polyglue::Status::Ok;
    auto observed = polyglue::Status::Ok;
    const auto status = AbiBoundary::callRuntime(&Runtime::observe, operation, observed);
    *terminal = observed;
    return status;
}

polyglue::abi::Status polyglue::CoreFunctions::asyncWatch(polyglue::abi::Token operation, polyglue::abi::Notification* notification) {
    if (!AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidDescriptor;
    }

    return AbiBoundary::callRuntime(&Runtime::watch, operation, *notification);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncOperationRelease(polyglue::abi::Token operation) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, operation, TicketKind::operation);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncComplete(polyglue::abi::Token completion, polyglue::abi::ContractId operationContract, polyglue::abi::Status status, polyglue::abi::AsyncPayload* payload) {
    if (!AbiBoundary::validPayload(payload) || (status != polyglue::Status::Ok && payload->data != nullptr)) {
        return polyglue::Status::InvalidDescriptor;
    }

    if (!polyglue::AsyncStatus::validOutcome(status)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::complete, completion, operationContract, static_cast<polyglue::Status>(status), *payload);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncFail(polyglue::abi::Token completion, polyglue::abi::ContractId operationContract, polyglue::abi::ErrorDetails* details) {
    polyglue::abi::AsyncPayload payload{details, polyglue::FailureDetails::destroy, 0};

    if (details == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_error_details_code(details);

    if (status == polyglue::Status::Ok || !polyglue::AsyncStatus::validOutcome(status)) {
        polyglue::FailureDetails::destroy(details);
        return polyglue::Status::InvalidArgument;
    }

    const auto completed = AbiBoundary::callRuntime(&Runtime::complete, completion, operationContract, static_cast<polyglue::Status>(status), payload);

    if (payload.data != nullptr) {
        polyglue::FailureDetails::destroy(payload.data);
    }

    return completed;
}

polyglue::abi::Status polyglue::CoreFunctions::asyncCompletionRetain(polyglue::abi::Token completion, polyglue::abi::Token* retained) {
    if (!AbiBoundary::aligned(retained) || !AbiBoundary::emptyToken(*retained)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::retainCompletion, completion, *retained);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncCompletionRelease(polyglue::abi::Token completion) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, completion, TicketKind::completion);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncExecutionCancelled(polyglue::abi::Token execution, std::uint8_t* cancelled) {
    if (!AbiBoundary::aligned(cancelled)) {
        return polyglue::Status::InvalidArgument;
    }

    *cancelled = 0;
    return AbiBoundary::callRuntime(&Runtime::executionCancelled, execution, *cancelled);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncExecutionEnd(polyglue::abi::Token execution) {
    return AbiBoundary::callRuntime(&Runtime::executionEnd, execution);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncExecutionWatch(polyglue::abi::Token execution, polyglue::abi::Notification* notification) {
    if (!AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidDescriptor;
    }

    return AbiBoundary::callRuntime(&Runtime::watchExecution, execution, *notification);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncExecutionRelease(polyglue::abi::Token execution) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, execution, TicketKind::execution);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncDeliveryClaim(polyglue::abi::Token operation, polyglue::abi::ContractId operationContract, polyglue::abi::AsyncDelivery* delivery) {
    if (!AbiBoundary::aligned(delivery) || !AbiBoundary::emptyToken(delivery->owner) || delivery->data != nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    *delivery = {};
    return AbiBoundary::callRuntime(&Runtime::claimDelivery, operation, operationContract, *delivery);
}

polyglue::abi::Status polyglue::CoreFunctions::asyncDeliveryCommit(polyglue::abi::Token delivery, polyglue::abi::Status materialized) {
    if (!polyglue::AsyncStatus::validOutcome(materialized)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::commitDelivery, delivery, static_cast<polyglue::Status>(materialized));
}

polyglue::abi::Status polyglue::CoreFunctions::asyncDeliveryRelease(polyglue::abi::Token delivery) {
    return AbiBoundary::callRuntime(&Runtime::asyncRelease, delivery, TicketKind::delivery);
}
