#include <polyglue/bridge.h>

#include "abi-boundary.hpp"
#include "core-functions.hpp"
#include "runtime-failure.hpp"

namespace polyglue {

// The typed functions of C over the values the runtime keeps. The bridge describes each type, so one function serves the values of every module.
class TypedValues {
   public:
    static Status find(abi::Token token, std::uint32_t side, const void* view, std::uint64_t size, const abi::ValueType*& type) noexcept {
        const auto status = AbiBoundary::callRuntime(&Runtime::typeOf, token, side, type);

        if (status != Status::Ok) {
            return status;
        }

        return type == nullptr ? Status::InvalidState : fits(*type, view, size);
    }

    static Status fits(const abi::ValueType& type, const void* view, std::uint64_t size) noexcept { return size == type.size && (size == 0 || view != nullptr) ? Status::Ok : Status::InvalidArgument; }

    // The reader of a value that borrows from memory gives a place for the owner of that memory, which is checked before the value is taken.
    static Status findOutput(abi::Token token, const void* view, std::uint64_t size, const abi::Token* owner, const abi::ValueType*& type) noexcept {
        const auto status = find(token, abi::valueReader, view, size, type);
        const auto missing = status == Status::Ok && owner == nullptr && type->borrows != 0;
        return missing || (owner != nullptr && !AbiBoundary::emptyTokenOutput(owner)) ? Status::InvalidArgument : status;
    }

    // Writes the C value of a C++ value and gives the memory it borrows from to its owner.
    static Status write(const abi::ValueType& type, abi::Token scope, void* value, void* view, abi::Token* owner, abi::ErrorDetails** details) noexcept {
        abi::Payload memory{};
        auto status = static_cast<Status>(type.view(value, view, &memory, details));

        if (status == Status::Ok && memory.data != nullptr) {
            status = AbiBoundary::callRuntime(&Runtime::keepValue, scope, memory, *owner);
        }

        if (memory.data != nullptr) {
            memory.destroy(memory.data);
        }

        return status;
    }

    static void discard(abi::Payload& value) noexcept {
        if (value.data != nullptr) {
            value.destroy(value.data);
        }
    }

    // Writes a result, or gives the error details its implementation published.
    static Status deliver(const abi::ValueType& type, abi::Token operation, const abi::AsyncDelivery& delivery, void* result, abi::Token* owner, abi::ErrorDetails** details) noexcept {
        if (delivery.status == Status::Ok) {
            return write(type, operation, const_cast<void*>(delivery.data), result, owner, details);
        }

        if (delivery.data != nullptr) {
            polyglue_error_details_copy(static_cast<const abi::ErrorDetails*>(delivery.data), details);
        }

        return static_cast<Status>(delivery.status);
    }

    static Status take(abi::Token operation, void* result, std::uint64_t size, abi::Token* owner, abi::ErrorDetails** details) noexcept {
        const abi::ValueType* type = nullptr;
        const auto found = findOutput(operation, result, size, owner, type);

        if (found != Status::Ok) {
            return found;
        }

        abi::AsyncDelivery delivery{};
        const auto claimed = CoreFunctions::asyncDeliveryClaim(operation, type->contract, &delivery);

        if (claimed != Status::Ok) {
            return static_cast<Status>(claimed);
        }

        // The commit comes first, so a caller that cancels receives nothing instead of a ticket that nobody releases.
        auto status = static_cast<Status>(CoreFunctions::asyncDeliveryCommit(delivery.owner, Status::Ok));

        if (status == Status::Ok) {
            status = deliver(*type, operation, delivery, result, owner, details);
        }

        CoreFunctions::asyncDeliveryRelease(delivery.owner);
        return status;
    }

    static Status complete(abi::Completion completion, const void* result, std::uint64_t size, abi::ErrorDetails** details) noexcept {
        const abi::ValueType* type = nullptr;
        const auto found = find(completion.completion, abi::valueWriter, result, size, type);

        if (found != Status::Ok) {
            return found;
        }

        abi::Payload value{};
        const auto read = static_cast<Status>(type->read(result, &value, details));

        // A result that cannot cross ends the call with that failure, so its caller never waits for another one.
        if (read != Status::Ok) {
            CoreFunctions::asyncSettle(completion.completion, type->contract, read, &value);
            return read;
        }

        const auto settled = CoreFunctions::asyncSettle(completion.completion, type->contract, Status::Ok, &value);
        discard(value);
        return static_cast<Status>(settled);
    }

    static Status takeItem(abi::Token subscription, std::uint8_t* present, void* item, std::uint64_t size, abi::Token* owner, abi::ErrorDetails** details) noexcept {
        if (present == nullptr) {
            return Status::InvalidArgument;
        }

        const abi::ValueType* type = nullptr;
        const auto found = findOutput(subscription, item, size, owner, type);

        if (found != Status::Ok) {
            return found;
        }

        abi::StreamEvent event{};
        const auto pulled = CoreFunctions::streamPull(subscription, &event);

        if (pulled != Status::Ok) {
            return static_cast<Status>(pulled);
        }

        *present = event.kind == abi::streamItem ? 1 : 0;
        auto status = static_cast<Status>(event.status);

        if (event.kind == abi::streamItem) {
            status = write(*type, subscription, event.item.data, item, owner, details);
        } else if (event.item.data != nullptr) {
            polyglue_error_details_copy(static_cast<const abi::ErrorDetails*>(event.item.data), details);
        }

        discard(event.item);
        return status;
    }

    static Status offerItem(abi::Token producer, const void* item, std::uint64_t size, abi::ErrorDetails** details) noexcept {
        const abi::ValueType* type = nullptr;
        const auto found = find(producer, abi::valueWriter, item, size, type);

        // Nobody reads a stream before its source crosses to a reader, which names the type.
        if (found == Status::InvalidState) {
            // clang-format off
            return AbiBoundary::withStream(producer, TicketKind::streamProducer, [](Stream& stream) { return stream.unread(); });
            // clang-format on
        }

        if (found != Status::Ok) {
            return found;
        }

        abi::Payload value{};
        const auto read = static_cast<Status>(type->read(item, &value, details));

        if (read != Status::Ok) {
            return read;
        }

        const auto pushed = CoreFunctions::streamPush(producer, &value);
        discard(value);
        return static_cast<Status>(pushed);
    }
};

}  // namespace polyglue

using polyglue::AbiBoundary;
using polyglue::CoreFunctions;
using polyglue::RuntimeFailure;
using polyglue::TypedValues;

polyglue::abi::Status CoreFunctions::valueAdopt(polyglue::abi::Token scope, polyglue::abi::Payload* memory, polyglue::abi::Token* owner) {
    if (!AbiBoundary::validPayload(memory) || memory->data == nullptr || !AbiBoundary::emptyTokenOutput(owner)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&polyglue::Runtime::keepValue, scope, *memory, *owner);
}

polyglue::abi::Status CoreFunctions::valueBind(polyglue::abi::Token token, std::uint32_t side, const polyglue::abi::ValueType* type) {
    if (side != polyglue::abi::valueReader && side != polyglue::abi::valueWriter) {
        return polyglue::Status::InvalidArgument;
    }

    if (type == nullptr || type->read == nullptr || type->view == nullptr) {
        return polyglue::Status::InvalidDescriptor;
    }

    return AbiBoundary::callRuntime(&polyglue::Runtime::bindType, token, side, type);
}

polyglue::abi::Status CoreFunctions::asyncFail(polyglue::abi::Completion completion, polyglue::abi::Status status, polyglue::abi::BytesView message) {
    polyglue::abi::ContractId contract{};
    const auto found = AbiBoundary::callRuntime(&polyglue::Runtime::contractOf, completion.completion, contract);

    if (found != polyglue::Status::Ok) {
        return found;
    }

    polyglue::abi::ErrorDetails* failure = nullptr;
    polyglue_error_details_publish(&failure, status, polyglue_text(completion.operation), polyglue_text("provider"), message);

    if (failure == nullptr) {
        polyglue::abi::Payload empty{};
        return status == polyglue::Status::Ok ? polyglue::Status::InvalidArgument : CoreFunctions::asyncSettle(completion.completion, contract, status, &empty);
    }

    return CoreFunctions::asyncSettleFailure(completion.completion, contract, failure);
}

polyglue::abi::Status CoreFunctions::asyncCancelled(polyglue::abi::Completion completion, std::uint8_t* cancelled) {
    return CoreFunctions::asyncExecutionCancelled(completion.execution, cancelled);
}

polyglue::abi::Status CoreFunctions::asyncOnCancel(polyglue::abi::Completion completion, polyglue::abi::Notification* notification) {
    return CoreFunctions::asyncExecutionWatch(completion.execution, notification);
}

polyglue::abi::Status CoreFunctions::asyncEnd(polyglue::abi::Completion completion) {
    const auto ended = CoreFunctions::asyncExecutionEnd(completion.execution);

    if (ended != polyglue::Status::Ok) {
        return ended;
    }

    CoreFunctions::asyncExecutionRelease(completion.execution);
    return CoreFunctions::asyncCompletionRelease(completion.completion);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_submit(polyglue_reply* reply, const void* result, uint64_t size, polyglue_error_details** details) {
    if (!RuntimeFailure::validOutput(details)) {
        return polyglue::Status::InvalidArgument;
    }

    auto status = reply == nullptr || reply->value.data != nullptr ? polyglue::Status::InvalidState : TypedValues::fits(*reply->type, result, size);

    if (status == polyglue::Status::Ok) {
        status = static_cast<polyglue::Status>(reply->type->read(result, &reply->value, details));
    }

    return RuntimeFailure::report(details, "polyglue_submit", status);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_fail(polyglue_status status, polyglue_bytes_view message, polyglue_error_details** details) {
    polyglue_error_details_publish(details, status, polyglue_text(""), polyglue_text("provider"), message);
    return status;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_take(polyglue_token operation, void* result, uint64_t size, polyglue_token* owner, polyglue_error_details** details) {
    return RuntimeFailure::validOutput(details) ? RuntimeFailure::report(details, "polyglue_async_take", TypedValues::take(operation, result, size, owner, details)) : polyglue::Status::InvalidArgument;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_async_complete(polyglue_completion completion, const void* result, uint64_t size, polyglue_error_details** details) {
    return RuntimeFailure::validOutput(details) ? RuntimeFailure::report(details, "polyglue_async_complete", TypedValues::complete(completion, result, size, details)) : polyglue::Status::InvalidArgument;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_take(polyglue_token subscription, uint8_t* present, void* item, uint64_t size, polyglue_token* owner, polyglue_error_details** details) {
    return RuntimeFailure::validOutput(details) ? RuntimeFailure::report(details, "polyglue_stream_take", TypedValues::takeItem(subscription, present, item, size, owner, details)) : polyglue::Status::InvalidArgument;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_offer(polyglue_token producer, const void* item, uint64_t size, polyglue_error_details** details) {
    return RuntimeFailure::validOutput(details) ? RuntimeFailure::report(details, "polyglue_stream_offer", TypedValues::offerItem(producer, item, size, details)) : polyglue::Status::InvalidArgument;
}
