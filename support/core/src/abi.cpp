#include <polyglue/abi.h>
#include <polyglue/data.h>
#include <polyglue/executor.h>
#include <polyglue/stream.h>

#include <atomic>
#include <new>
#include <string>
#include <vector>

#include "abi-boundary.hpp"
#include "async-status.hpp"
#include "core-functions.hpp"
#include "data-access.hpp"
#include "failure-details.hpp"
#include "runtime-failure.hpp"

using polyglue::AbiBoundary;
using polyglue::Runtime;
using polyglue::RuntimeFailure;
using polyglue::TicketKind;

polyglue::abi::Status polyglue::CoreFunctions::contextOpen(const polyglue::abi::ContextOptions* options, polyglue::abi::Token* control) {
    if (!AbiBoundary::aligned(control)) {
        return polyglue::Status::InvalidArgument;
    }

    *control = {};
    polyglue::ContextLimits limits;
    bool tracing = false;
    const auto checked = AbiBoundary::contextLimits(options, limits, tracing);

    if (checked != polyglue::Status::Ok) {
        return checked;
    }

    return AbiBoundary::callRuntime(&Runtime::open, limits, tracing, *control);
}

polyglue::abi::Status polyglue::CoreFunctions::contextClose(polyglue::abi::Token control) {
    return AbiBoundary::callRuntime(&Runtime::close, control);
}

polyglue::abi::Status polyglue::CoreFunctions::contextRelease(polyglue::abi::Token control) {
    return AbiBoundary::callRuntime(&Runtime::releaseContext, control);
}

polyglue::abi::Status polyglue::CoreFunctions::contextReference(polyglue::abi::Token ticket, polyglue::abi::Token* reference) {
    if (!AbiBoundary::aligned(reference)) {
        return polyglue::Status::InvalidArgument;
    }

    *reference = {};
    return AbiBoundary::callRuntime(&Runtime::referenceContext, ticket, *reference);
}

polyglue::abi::Status polyglue::CoreFunctions::contextReferenceRelease(polyglue::abi::Token reference) {
    return AbiBoundary::callRuntime(&Runtime::releaseReference, reference);
}

polyglue::abi::Status polyglue::CoreFunctions::contextAwaitClosed(polyglue::abi::Token control, uint64_t timeoutMilliseconds) {
    return AbiBoundary::callRuntime(&Runtime::awaitContext, control, timeoutMilliseconds);
}

polyglue::abi::Status polyglue::CoreFunctions::contextCountsRead(polyglue::abi::Token control, polyglue::abi::ContextCounts* counts) {
    const auto valid = AbiBoundary::contextCounts(counts);

    if (valid != polyglue::Status::Ok) {
        return valid;
    }

    return AbiBoundary::callRuntime(&Runtime::countContext, control, *counts);
}

polyglue::abi::Status polyglue::CoreFunctions::contextTraceRead(polyglue::abi::Token control, polyglue::abi::TraceEvent* events, uint32_t capacity, uint32_t* count, uint64_t* dropped) {
    if (!AbiBoundary::aligned(count) || !AbiBoundary::aligned(dropped) || (capacity > 0 && !AbiBoundary::aligned(events))) {
        return polyglue::Status::InvalidArgument;
    }

    *count = 0;
    *dropped = 0;
    return AbiBoundary::callRuntime(&Runtime::readTrace, control, events, capacity, *count, *dropped);
}

polyglue::abi::Status polyglue::CoreFunctions::contextAttach(polyglue::abi::Token scope, const polyglue::abi::Executor* owner, polyglue::abi::Entry entry, polyglue::abi::Token* attachment) {
    if (!AbiBoundary::aligned(attachment) || (entry != polyglue::abi::entryOwnerThread && entry != polyglue::abi::entryAnyThread)) {
        return polyglue::Status::InvalidArgument;
    }

    *attachment = {};
    const auto valid = AbiBoundary::validExecutor(owner);

    if (valid != polyglue::Status::Ok) {
        return valid;
    }

    return AbiBoundary::callRuntime(&Runtime::attach, scope, *owner, entry == polyglue::abi::entryAnyThread, *attachment);
}

polyglue::abi::Status polyglue::CoreFunctions::attachmentBindExecutor(polyglue::abi::Token attachment, polyglue::abi::BytesView name, const polyglue::abi::Executor* executor) {
    std::string key;
    const auto named = AbiBoundary::executorName(name, key);

    if (named != polyglue::Status::Ok) {
        return named;
    }

    const auto valid = AbiBoundary::validExecutor(executor);

    if (valid != polyglue::Status::Ok) {
        return valid;
    }

    return AbiBoundary::callRuntime(&Runtime::bindExecutor, attachment, key, *executor);
}

polyglue::abi::Status polyglue::CoreFunctions::attachmentIsCurrent(polyglue::abi::Token attachment, polyglue::abi::BytesView name, uint8_t* current) {
    if (current == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    *current = 0;
    std::string key;
    const auto named = AbiBoundary::executorName(name, key);

    if (named != polyglue::Status::Ok) {
        return named;
    }

    polyglue::AttachmentLease lease;
    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = AbiBoundary::callRuntime(&Runtime::resolveExecutor, attachment, key, lease, executor);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    *current = executor->isCurrent() ? 1 : 0;
    return polyglue::Status::Ok;
}

polyglue::abi::Status polyglue::CoreFunctions::attachmentSubmit(polyglue::abi::Token attachment, polyglue::abi::BytesView name, polyglue::abi::Task task) {
    if (task.run == nullptr || task.abandon == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    std::string key;
    const auto named = AbiBoundary::executorName(name, key);

    if (named != polyglue::Status::Ok) {
        return named;
    }

    polyglue::AttachmentLease lease;
    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = AbiBoundary::callRuntime(&Runtime::resolveExecutor, attachment, key, lease, executor);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    // A rejected task stays with the caller, so any scheduler failure maps to one rejection status.
    return executor->submit(task) == polyglue::Status::Ok ? polyglue::Status::Ok : polyglue::Status::SchedulerRejected;
}

polyglue::abi::Status polyglue::CoreFunctions::attachmentClose(polyglue::abi::Token attachment) {
    return AbiBoundary::callRuntime(&Runtime::closeAttachment, attachment);
}

polyglue::abi::Status polyglue::CoreFunctions::attachmentAwaitClosed(polyglue::abi::Token attachment, uint64_t timeoutMilliseconds) {
    return AbiBoundary::callRuntime(&Runtime::awaitAttachment, attachment, timeoutMilliseconds);
}

polyglue::abi::Status polyglue::CoreFunctions::attachmentRelease(polyglue::abi::Token attachment) {
    return AbiBoundary::callRuntime(&Runtime::releaseAttachment, attachment);
}

polyglue::abi::Status polyglue::CoreFunctions::attachmentHold(polyglue::abi::Token attachment, polyglue::abi::Token ticket) {
    return AbiBoundary::callRuntime(&Runtime::hold, attachment, ticket);
}

polyglue::abi::Status polyglue::CoreFunctions::providerCreate(polyglue::abi::Token scope, const polyglue::abi::ProviderDescriptor* descriptor, polyglue::abi::Token* owner) {
    if (!AbiBoundary::aligned(owner) || AbiBoundary::overlaps(owner, sizeof(*owner), descriptor, sizeof(*descriptor))) {
        return polyglue::Status::InvalidArgument;
    }

    if (!AbiBoundary::aligned(descriptor) || descriptor->header.structSize != sizeof(*descriptor) || !AbiBoundary::aligned(descriptor->table) || descriptor->table->structSize < sizeof(polyglue::abi::AbiHeader) || descriptor->destroy == nullptr) {
        *owner = {};
        return polyglue::Status::InvalidDescriptor;
    }

    if (descriptor->viewCount > polyglue::abi::providerMaxViews || (descriptor->viewCount != 0 && !AbiBoundary::aligned(descriptor->views))) {
        *owner = {};
        return polyglue::Status::InvalidDescriptor;
    }

    for (std::uint32_t index = 0; index < descriptor->viewCount; ++index) {
        const auto* table = descriptor->views[index].table;

        if (!AbiBoundary::aligned(table) || table->structSize < sizeof(polyglue::abi::AbiHeader)) {
            *owner = {};
            return polyglue::Status::InvalidDescriptor;
        }

        if (table->abiVersion != polyglue::abi::abiVersion) {
            *owner = {};
            return polyglue::Status::IncompatibleAbi;
        }
    }

    if (AbiBoundary::overlaps(owner, sizeof(*owner), descriptor->table, descriptor->table->structSize)) {
        return polyglue::Status::InvalidArgument;
    }

    *owner = {};

    if (descriptor->header.abiVersion != polyglue::abi::abiVersion || descriptor->table->abiVersion != polyglue::abi::abiVersion) {
        return polyglue::Status::IncompatibleAbi;
    }

    return AbiBoundary::callRuntime(&Runtime::create, scope, *descriptor, *owner);
}

polyglue::abi::Status polyglue::CoreFunctions::providerRetain(polyglue::abi::Token owner, polyglue::abi::Token* retained) {
    if (!AbiBoundary::aligned(retained)) {
        return polyglue::Status::InvalidArgument;
    }

    *retained = {};
    return AbiBoundary::callRuntime(&Runtime::retain, owner, *retained);
}

polyglue::abi::Status polyglue::CoreFunctions::providerRelease(polyglue::abi::Token owner) {
    return AbiBoundary::callRuntime(&Runtime::retire, owner, TicketKind::provider);
}

polyglue::abi::Status polyglue::CoreFunctions::providerWeaken(polyglue::abi::Token owner, polyglue::abi::Token* weak) {
    if (!AbiBoundary::aligned(weak)) {
        return polyglue::Status::InvalidArgument;
    }

    *weak = {};
    return AbiBoundary::callRuntime(&Runtime::weaken, owner, *weak);
}

polyglue::abi::Status polyglue::CoreFunctions::weakUpgrade(polyglue::abi::Token weak, polyglue::abi::Token* owner, uint32_t* present) {
    if (!AbiBoundary::aligned(owner) || !AbiBoundary::aligned(present)) {
        return polyglue::Status::InvalidArgument;
    }

    *owner = {};
    *present = 0;
    return AbiBoundary::callRuntime(&Runtime::upgrade, weak, *owner, *present);
}

polyglue::abi::Status polyglue::CoreFunctions::weakRetain(polyglue::abi::Token weak, polyglue::abi::Token* retained) {
    if (!AbiBoundary::aligned(retained)) {
        return polyglue::Status::InvalidArgument;
    }

    *retained = {};
    return AbiBoundary::callRuntime(&Runtime::copyWeak, weak, *retained);
}

polyglue::abi::Status polyglue::CoreFunctions::weakRelease(polyglue::abi::Token weak) {
    return AbiBoundary::callRuntime(&Runtime::forget, weak);
}

polyglue::abi::Status polyglue::CoreFunctions::transferCreate(polyglue::abi::Token owner, polyglue::abi::Token destination, polyglue::abi::Token* transfer) {
    if (!AbiBoundary::aligned(transfer)) {
        return polyglue::Status::InvalidArgument;
    }

    *transfer = {};
    return AbiBoundary::callRuntime(&Runtime::createTransfer, owner, destination, *transfer);
}

polyglue::abi::Status polyglue::CoreFunctions::transferClaim(polyglue::abi::Token transfer, polyglue::abi::Token destination, polyglue::abi::Token* owner) {
    if (!AbiBoundary::aligned(owner)) {
        return polyglue::Status::InvalidArgument;
    }

    *owner = {};
    return AbiBoundary::callRuntime(&Runtime::claimTransfer, transfer, destination, *owner);
}

polyglue::abi::Status polyglue::CoreFunctions::transferAbandon(polyglue::abi::Token transfer) {
    return AbiBoundary::callRuntime(&Runtime::abandonTransfer, transfer);
}

polyglue::abi::Status polyglue::CoreFunctions::providerLease(polyglue::abi::Token owner, uint32_t flags, polyglue::abi::Token* lease) {
    if (!AbiBoundary::aligned(lease) || flags > polyglue::abi::leaseOneShot) {
        return polyglue::Status::InvalidArgument;
    }

    *lease = {};
    return AbiBoundary::callRuntime(&Runtime::lease, owner, flags, *lease);
}

polyglue::abi::Status polyglue::CoreFunctions::providerRevoke(polyglue::abi::Token lease) {
    return AbiBoundary::callRuntime(&Runtime::retire, lease, TicketKind::lease);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_enter(polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize, polyglue_provider_call* call, polyglue_error_details** details) {
    if (!RuntimeFailure::validOutput(details)) {
        return polyglue::Status::InvalidArgument;
    }

    if (!AbiBoundary::aligned(call)) {
        return RuntimeFailure::report(details, "polyglue_provider_enter", polyglue::Status::InvalidArgument);
    }

    *call = {};
    return RuntimeFailure::report(details, "polyglue_provider_enter", AbiBoundary::callRuntime(&Runtime::enter, owner, contract, tableSize, *call, details));
}

polyglue::abi::Status polyglue::CoreFunctions::providerSupports(polyglue::abi::Token owner, polyglue::abi::ContractId contract, uint32_t tableSize) {
    return AbiBoundary::callRuntime(&Runtime::supports, owner, contract, tableSize);
}

polyglue::abi::Status polyglue::CoreFunctions::providerLeave(polyglue::abi::Token pin) {
    return AbiBoundary::callRuntime(&Runtime::retire, pin, TicketKind::invocation);
}

polyglue::abi::Status polyglue::CoreFunctions::streamCreate(polyglue::abi::Token scope, uint32_t capacity, polyglue::abi::Token* producer, polyglue::abi::Token* source) {
    if (!AbiBoundary::emptyTokenOutput(producer) || !AbiBoundary::emptyTokenOutput(source) || producer == source || capacity == 0 || capacity > polyglue::abi::streamMaxCapacity) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::createStream, scope, capacity, *producer, *source);
}

polyglue::abi::Status polyglue::CoreFunctions::streamSubscribe(polyglue::abi::Token source, polyglue::abi::Token* subscription) {
    if (!AbiBoundary::emptyTokenOutput(subscription)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::subscribeStream, source, *subscription);
}

polyglue::abi::Status polyglue::CoreFunctions::streamRequest(polyglue::abi::Token subscription, uint64_t count) {
    if (count == 0) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(subscription, TicketKind::streamSubscription, [count](polyglue::Stream& stream) { return stream.request(count); });
}

polyglue::abi::Status polyglue::CoreFunctions::streamWatch(polyglue::abi::Token subscription, polyglue::abi::Notification* notification) {
    if (!polyglue::AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(subscription, TicketKind::streamSubscription, [notification](polyglue::Stream& stream) { return stream.watchConsumer(*notification); });
}

polyglue::abi::Status polyglue::CoreFunctions::streamTake(polyglue::abi::Token subscription, polyglue::abi::StreamEvent* event) {
    if (!AbiBoundary::aligned(event)) {
        return polyglue::Status::InvalidArgument;
    }

    *event = {};
    return AbiBoundary::withStream(subscription, TicketKind::streamSubscription, [event](polyglue::Stream& stream) { return stream.take(*event); });
}

polyglue::abi::Status polyglue::CoreFunctions::streamCancel(polyglue::abi::Token subscription) {
    return AbiBoundary::callRuntime(&Runtime::cancelStream, subscription);
}

polyglue::abi::Status polyglue::CoreFunctions::streamOffer(polyglue::abi::Token producer, polyglue::abi::AsyncPayload* item) {
    if (!AbiBoundary::validPayload(item)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(producer, TicketKind::streamProducer, [item](polyglue::Stream& stream) { return stream.offer(*item); });
}

polyglue::abi::Status polyglue::CoreFunctions::streamProducerWatch(polyglue::abi::Token producer, polyglue::abi::Notification* notification) {
    if (!polyglue::AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(producer, TicketKind::streamProducer, [notification](polyglue::Stream& stream) { return stream.watchProducer(*notification); });
}

polyglue::abi::Status polyglue::CoreFunctions::streamProducerCancelWatch(polyglue::abi::Token producer, polyglue::abi::Notification* notification) {
    if (!polyglue::AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(producer, TicketKind::streamProducer, [notification](polyglue::Stream& stream) { return stream.watchCancellation(*notification); });
}

polyglue::abi::Status polyglue::CoreFunctions::streamEnd(polyglue::abi::Token producer, polyglue::abi::Status status) {
    polyglue::abi::AsyncPayload failure{};

    if (!polyglue::AsyncStatus::validOutcome(status)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(producer, TicketKind::streamProducer, [status, &failure](polyglue::Stream& stream) { return stream.end(static_cast<polyglue::Status>(status), failure); });
}

polyglue::abi::Status polyglue::CoreFunctions::streamFail(polyglue::abi::Token producer, polyglue::abi::ErrorDetails* details) {
    polyglue::abi::AsyncPayload failure{details, polyglue::FailureDetails::destroy, 0};

    if (details == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_error_details_code(details);

    if (status == polyglue::Status::Ok || !polyglue::AsyncStatus::validOutcome(status)) {
        polyglue::FailureDetails::destroy(details);
        return polyglue::Status::InvalidArgument;
    }

    const auto ended = AbiBoundary::withStream(producer, TicketKind::streamProducer, [status, &failure](polyglue::Stream& stream) { return stream.end(static_cast<polyglue::Status>(status), failure); });

    if (failure.data != nullptr) {
        polyglue::FailureDetails::destroy(failure.data);
    }

    return ended;
}

polyglue::abi::Status polyglue::CoreFunctions::streamRelease(polyglue::abi::Token ticket) {
    return AbiBoundary::callRuntime(&Runtime::releaseStream, ticket);
}

namespace polyglue {

// Owned data enters the runtime through one admission path, and copies are counted so tests can prove a transfer did not copy.
class DataAbi {
   public:
    static inline std::atomic<uint64_t> copies{0};
    static inline std::atomic<uint64_t> copiedBytes{0};

    // The builder is called in place, because a type-erased one allocates before this function can turn a failure into a status.
    template <typename Build>
    static Status publish(abi::Token scope, std::uint64_t bytes, const Build& build, abi::Token* owner) noexcept {
        std::shared_ptr<Context> context;
        auto status = AbiBoundary::callRuntime(&Runtime::admitData, scope, context);

        if (status != Status::Ok) {
            return status;
        }

        // The bytes are reserved before the build allocates them, and a refused adoption leaves the memory with its caller.
        ResourceReservation reservation;

        if (!reservation.acquire(context->ownedBytes, bytes)) {
            return Status::ResourceExhausted;
        }

        std::shared_ptr<DataStorage> storage;

        try {
            storage = build(std::move(context), std::move(reservation));
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }

        return AbiBoundary::callRuntime(&Runtime::createData, scope, std::move(storage), *owner);
    }

    template <typename Action>
    static abi::Status access(const DataTicket& ticket, Action action) {
        const DataAccess entered(*ticket.storage);
        return action();
    }
};

}  // namespace polyglue

using polyglue::DataAbi;

polyglue::abi::Status polyglue::CoreFunctions::dataAllocate(polyglue::abi::Token scope, uint64_t size, polyglue::abi::Token* owner) {
    if (!AbiBoundary::emptyTokenOutput(owner) || size > polyglue::abi::maxOwnedBufferBytes) {
        return polyglue::Status::InvalidArgument;
    }

    return DataAbi::publish(scope, size, [size](std::shared_ptr<polyglue::Context> context, polyglue::ResourceReservation reservation) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::move(reservation), std::vector<uint8_t>(static_cast<std::size_t>(size))); }, owner);
}

polyglue::abi::Status polyglue::CoreFunctions::dataCopy(polyglue::abi::Token scope, polyglue::abi::BytesView bytes, polyglue::abi::Token* owner) {
    if (!AbiBoundary::emptyTokenOutput(owner) || bytes.size > polyglue::abi::maxOwnedBufferBytes || (bytes.size != 0 && bytes.data == nullptr)) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = DataAbi::publish(scope, bytes.size, [bytes](std::shared_ptr<polyglue::Context> context, polyglue::ResourceReservation reservation) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::move(reservation), std::vector<uint8_t>(bytes.data, bytes.data + bytes.size)); }, owner);

    if (status == polyglue::Status::Ok) {
        DataAbi::copies.fetch_add(1, std::memory_order_relaxed);
        DataAbi::copiedBytes.fetch_add(bytes.size, std::memory_order_relaxed);
    }

    return status;
}

polyglue::abi::Status polyglue::CoreFunctions::dataAdopt(polyglue::abi::Token scope, uint8_t* data, uint64_t size, polyglue::abi::DataDeleter deleter, void* cookie, polyglue::abi::Token* owner) {
    if (!AbiBoundary::emptyTokenOutput(owner) || deleter == nullptr || size > polyglue::abi::maxOwnedBufferBytes || (size != 0 && data == nullptr)) {
        return polyglue::Status::InvalidArgument;
    }

    return DataAbi::publish(scope, size, [=](std::shared_ptr<polyglue::Context> context, polyglue::ResourceReservation reservation) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::move(reservation), data, size, deleter, cookie); }, owner);
}

polyglue::abi::Status polyglue::CoreFunctions::dataLend(polyglue::abi::Token scope, uint8_t* data, uint64_t size, uint8_t writable, polyglue::abi::Token* owner) {
    if (!AbiBoundary::emptyTokenOutput(owner) || writable > 1 || (size != 0 && data == nullptr)) {
        return polyglue::Status::InvalidArgument;
    }

    return DataAbi::publish(scope, 0, [=](std::shared_ptr<polyglue::Context> context, polyglue::ResourceReservation) { return std::make_shared<polyglue::DataStorage>(std::move(context), data, size, writable == 1); }, owner);
}

polyglue::abi::Status polyglue::CoreFunctions::dataRevoke(polyglue::abi::Token owner) {
    return AbiBoundary::callRuntime(&Runtime::revokeData, owner);
}

polyglue::abi::Status polyglue::CoreFunctions::dataSlice(polyglue::abi::Token owner, uint64_t offset, uint64_t length, polyglue::abi::Token* slice) {
    if (!AbiBoundary::emptyTokenOutput(slice)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::deriveData, owner, offset, length, false, *slice);
}

polyglue::abi::Status polyglue::CoreFunctions::dataRetain(polyglue::abi::Token owner, polyglue::abi::Token* retained) {
    if (!AbiBoundary::emptyTokenOutput(retained)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::deriveData, owner, uint64_t{0}, uint64_t{0}, true, *retained);
}

polyglue::abi::Status polyglue::CoreFunctions::dataRelease(polyglue::abi::Token owner) {
    return AbiBoundary::callRuntime(&Runtime::releaseData, owner);
}

polyglue::abi::Status polyglue::CoreFunctions::dataSize(polyglue::abi::Token owner, uint64_t* size) {
    if (!AbiBoundary::aligned(size)) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::DataTicket ticket;
    const auto status = AbiBoundary::callRuntime(&Runtime::findData, owner, ticket);
    *size = status == polyglue::Status::Ok ? ticket.length : 0;
    return status;
}

polyglue::abi::Status polyglue::CoreFunctions::dataRead(polyglue::abi::Token owner, polyglue::abi::DataReader reader, void* cookie) {
    if (reader == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::DataTicket ticket;
    const auto status = AbiBoundary::callRuntime(&Runtime::beginDataAccess, owner, false, ticket);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    // The lease keeps the storage and range alive while the reader runs outside every runtime lock.
    const auto read = DataAbi::access(ticket, [&] { return reader(cookie, polyglue::abi::BytesView{ticket.storage->data() + ticket.offset, ticket.length}); });
    Runtime::instance().endDataAccess(ticket, false);
    return read;
}

polyglue::abi::Status polyglue::CoreFunctions::dataWrite(polyglue::abi::Token owner, polyglue::abi::DataWriter writer, void* cookie) {
    if (writer == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::DataTicket ticket;
    const auto status = AbiBoundary::callRuntime(&Runtime::beginDataAccess, owner, true, ticket);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    const auto written = DataAbi::access(ticket, [&] { return writer(cookie, polyglue::abi::MutableBytesView{ticket.storage->data() + ticket.offset, ticket.length}); });
    Runtime::instance().endDataAccess(ticket, true);
    return written;
}

extern "C" void POLYGLUE_CALL polyglue_data_copy_count(uint64_t* copies, uint64_t* bytes) {
    if (copies != nullptr) {
        *copies = DataAbi::copies.load(std::memory_order_relaxed);
    }

    if (bytes != nullptr) {
        *bytes = DataAbi::copiedBytes.load(std::memory_order_relaxed);
    }
}
