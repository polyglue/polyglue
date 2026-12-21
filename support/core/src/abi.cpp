#include <polyglue/abi.h>
#include <polyglue/data.h>
#include <polyglue/executor.h>
#include <polyglue/stream.h>

#include <atomic>
#include <functional>
#include <new>
#include <string>
#include <vector>

#include "abi-boundary.hpp"
#include "async-status.hpp"
#include "failure-details.hpp"

using polyglue::AbiBoundary;
using polyglue::Runtime;
using polyglue::TicketKind;

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_open(const polyglue_context_options* options, polyglue_token* control) {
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

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_close(polyglue_token control) {
    return AbiBoundary::callRuntime(&Runtime::close, control);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_release(polyglue_token control) {
    return AbiBoundary::callRuntime(&Runtime::releaseContext, control);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_reference(polyglue_token ticket, polyglue_token* reference) {
    if (!AbiBoundary::aligned(reference)) {
        return polyglue::Status::InvalidArgument;
    }

    *reference = {};
    return AbiBoundary::callRuntime(&Runtime::referenceContext, ticket, *reference);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_reference_release(polyglue_token reference) {
    return AbiBoundary::callRuntime(&Runtime::releaseReference, reference);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_await_closed(polyglue_token control, uint64_t timeoutMilliseconds) {
    return AbiBoundary::callRuntime(&Runtime::awaitContext, control, timeoutMilliseconds);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_counts_read(polyglue_token control, polyglue_context_counts* counts) {
    const auto valid = AbiBoundary::contextCounts(counts);

    if (valid != polyglue::Status::Ok) {
        return valid;
    }

    return AbiBoundary::callRuntime(&Runtime::countContext, control, *counts);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_trace_read(polyglue_token control, polyglue_trace_event* events, uint32_t capacity, uint32_t* count, uint64_t* dropped) {
    if (!AbiBoundary::aligned(count) || !AbiBoundary::aligned(dropped) || (capacity > 0 && !AbiBoundary::aligned(events))) {
        return polyglue::Status::InvalidArgument;
    }

    *count = 0;
    *dropped = 0;
    return AbiBoundary::callRuntime(&Runtime::readTrace, control, events, capacity, *count, *dropped);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_attach(polyglue_token scope, const polyglue_executor* owner, polyglue_entry entry, polyglue_token* attachment) {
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

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_bind_executor(polyglue_token attachment, polyglue_bytes_view name, const polyglue_executor* executor) {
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

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_is_current(polyglue_token attachment, polyglue_bytes_view name, uint8_t* current) {
    if (current == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    *current = 0;
    std::string key;
    const auto named = AbiBoundary::executorName(name, key);

    if (named != polyglue::Status::Ok) {
        return named;
    }

    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = AbiBoundary::callRuntime(&Runtime::resolveExecutor, attachment, key, executor);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    *current = executor->isCurrent() ? 1 : 0;
    return polyglue::Status::Ok;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_submit(polyglue_token attachment, polyglue_bytes_view name, polyglue_task task) {
    if (task.run == nullptr || task.abandon == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    std::string key;
    const auto named = AbiBoundary::executorName(name, key);

    if (named != polyglue::Status::Ok) {
        return named;
    }

    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = AbiBoundary::callRuntime(&Runtime::resolveExecutor, attachment, key, executor);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    // A rejected task stays with the caller, so any scheduler failure maps to one rejection status.
    return executor->submit(task) == polyglue::Status::Ok ? polyglue::Status::Ok : polyglue::Status::SchedulerRejected;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_close(polyglue_token attachment) {
    return AbiBoundary::callRuntime(&Runtime::closeAttachment, attachment);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_await_closed(polyglue_token attachment, uint64_t timeoutMilliseconds) {
    return AbiBoundary::callRuntime(&Runtime::awaitAttachment, attachment, timeoutMilliseconds);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_release(polyglue_token attachment) {
    return AbiBoundary::callRuntime(&Runtime::releaseAttachment, attachment);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_create(polyglue_token scope, const polyglue_provider_descriptor* descriptor, polyglue_token* owner) {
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

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_retain(polyglue_token owner, polyglue_token* retained) {
    if (!AbiBoundary::aligned(retained)) {
        return polyglue::Status::InvalidArgument;
    }

    *retained = {};
    return AbiBoundary::callRuntime(&Runtime::retain, owner, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_release(polyglue_token owner) {
    return AbiBoundary::callRuntime(&Runtime::retire, owner, TicketKind::provider);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_weaken(polyglue_token owner, polyglue_token* weak) {
    if (!AbiBoundary::aligned(weak)) {
        return polyglue::Status::InvalidArgument;
    }

    *weak = {};
    return AbiBoundary::callRuntime(&Runtime::weaken, owner, *weak);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_weak_upgrade(polyglue_token weak, polyglue_token* owner, uint32_t* present) {
    if (!AbiBoundary::aligned(owner) || !AbiBoundary::aligned(present)) {
        return polyglue::Status::InvalidArgument;
    }

    *owner = {};
    *present = 0;
    return AbiBoundary::callRuntime(&Runtime::upgrade, weak, *owner, *present);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_weak_retain(polyglue_token weak, polyglue_token* retained) {
    if (!AbiBoundary::aligned(retained)) {
        return polyglue::Status::InvalidArgument;
    }

    *retained = {};
    return AbiBoundary::callRuntime(&Runtime::copyWeak, weak, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_weak_release(polyglue_token weak) {
    return AbiBoundary::callRuntime(&Runtime::forget, weak);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_transfer_create(polyglue_token owner, polyglue_token destination, polyglue_token* transfer) {
    if (!AbiBoundary::aligned(transfer)) {
        return polyglue::Status::InvalidArgument;
    }

    *transfer = {};
    return AbiBoundary::callRuntime(&Runtime::createTransfer, owner, destination, *transfer);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_transfer_claim(polyglue_token transfer, polyglue_token destination, polyglue_token* owner) {
    if (!AbiBoundary::aligned(owner)) {
        return polyglue::Status::InvalidArgument;
    }

    *owner = {};
    return AbiBoundary::callRuntime(&Runtime::claimTransfer, transfer, destination, *owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_transfer_abandon(polyglue_token transfer) {
    return AbiBoundary::callRuntime(&Runtime::abandonTransfer, transfer);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_lease(polyglue_token owner, uint32_t flags, polyglue_token* lease) {
    if (!AbiBoundary::aligned(lease) || flags > polyglue::abi::leaseOneShot) {
        return polyglue::Status::InvalidArgument;
    }

    *lease = {};
    return AbiBoundary::callRuntime(&Runtime::lease, owner, flags, *lease);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_revoke(polyglue_token lease) {
    return AbiBoundary::callRuntime(&Runtime::retire, lease, TicketKind::lease);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_enter(polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize, polyglue_provider_call* call, polyglue_error_details** details) {
    if (!AbiBoundary::aligned(call) || (details != nullptr && !AbiBoundary::aligned(details))) {
        return polyglue::Status::InvalidArgument;
    }

    *call = {};
    return AbiBoundary::callRuntime(&Runtime::enter, owner, contract, tableSize, *call, details);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_supports(polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize) {
    return AbiBoundary::callRuntime(&Runtime::supports, owner, contract, tableSize);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_leave(polyglue_token pin) {
    return AbiBoundary::callRuntime(&Runtime::retire, pin, TicketKind::invocation);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_create(polyglue_token scope, uint32_t capacity, polyglue_token* producer, polyglue_token* source) {
    if (!AbiBoundary::emptyTokenOutput(producer) || !AbiBoundary::emptyTokenOutput(source) || producer == source || capacity == 0 || capacity > polyglue::abi::streamMaxCapacity) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::createStream, scope, capacity, *producer, *source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_subscribe(polyglue_token source, polyglue_token* subscription) {
    if (!AbiBoundary::emptyTokenOutput(subscription)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::subscribeStream, source, *subscription);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_request(polyglue_token subscription, uint64_t count) {
    if (count == 0) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(subscription, TicketKind::streamSubscription, [count](polyglue::Stream& stream) { return stream.request(count); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_watch(polyglue_token subscription, polyglue_notification* notification) {
    if (!polyglue::AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(subscription, TicketKind::streamSubscription, [notification](polyglue::Stream& stream) { return stream.watchConsumer(*notification); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_take(polyglue_token subscription, polyglue_stream_event* event) {
    if (!AbiBoundary::aligned(event)) {
        return polyglue::Status::InvalidArgument;
    }

    *event = {};
    return AbiBoundary::withStream(subscription, TicketKind::streamSubscription, [event](polyglue::Stream& stream) { return stream.take(*event); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_cancel(polyglue_token subscription) {
    return AbiBoundary::withStream(subscription, TicketKind::streamSubscription, [](polyglue::Stream& stream) { return stream.cancel(); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_offer(polyglue_token producer, polyglue_async_payload* item) {
    if (!AbiBoundary::aligned(item) || (item->data != nullptr && item->destroy == nullptr)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(producer, TicketKind::streamProducer, [item](polyglue::Stream& stream) { return stream.offer(*item); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_producer_watch(polyglue_token producer, polyglue_notification* notification) {
    if (!polyglue::AbiBoundary::validNotification(notification)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(producer, TicketKind::streamProducer, [notification](polyglue::Stream& stream) { return stream.watchProducer(*notification); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_end(polyglue_token producer, polyglue_status status) {
    polyglue::abi::AsyncPayload failure{};

    if (!polyglue::AsyncStatus::validOutcome(status)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::withStream(producer, TicketKind::streamProducer, [status, &failure](polyglue::Stream& stream) { return stream.end(static_cast<polyglue::Status>(status), failure); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_fail(polyglue_token producer, polyglue_error_details* details) {
    polyglue::abi::AsyncPayload failure{details, polyglue::FailureDetails::destroy};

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

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_release(polyglue_token ticket) {
    return AbiBoundary::callRuntime(&Runtime::releaseStream, ticket);
}

namespace polyglue {

// Owned data enters the runtime through one admission path, and copies are counted so tests can prove a transfer did not copy.
class DataAbi {
   public:
    static inline std::atomic<uint64_t> copies{0};
    static inline std::atomic<uint64_t> copiedBytes{0};

    static Status publish(abi::Token scope, const std::function<std::shared_ptr<DataStorage>(std::shared_ptr<Context>)>& build, abi::Token* owner) noexcept {
        std::shared_ptr<Context> context;
        auto status = AbiBoundary::callRuntime(&Runtime::admitData, scope, context);

        if (status != Status::Ok) {
            return status;
        }

        std::shared_ptr<DataStorage> storage;

        try {
            storage = build(std::move(context));
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }

        return AbiBoundary::callRuntime(&Runtime::createData, scope, std::move(storage), *owner);
    }
};

}  // namespace polyglue

using polyglue::DataAbi;

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_allocate(polyglue_token scope, uint64_t size, polyglue_token* owner) {
    if (!AbiBoundary::emptyTokenOutput(owner) || size > polyglue::abi::maxOwnedBufferBytes) {
        return polyglue::Status::InvalidArgument;
    }

    return DataAbi::publish(scope, [size](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::vector<uint8_t>(static_cast<std::size_t>(size))); }, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_copy(polyglue_token scope, polyglue_bytes_view bytes, polyglue_token* owner) {
    if (!AbiBoundary::emptyTokenOutput(owner) || bytes.size > polyglue::abi::maxOwnedBufferBytes || (bytes.size != 0 && bytes.data == nullptr)) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = DataAbi::publish(scope, [bytes](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::vector<uint8_t>(bytes.data, bytes.data + bytes.size)); }, owner);

    if (status == polyglue::Status::Ok) {
        DataAbi::copies.fetch_add(1, std::memory_order_relaxed);
        DataAbi::copiedBytes.fetch_add(bytes.size, std::memory_order_relaxed);
    }

    return status;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_adopt(polyglue_token scope, uint8_t* data, uint64_t size, polyglue_data_deleter deleter, void* cookie, polyglue_token* owner) {
    if (!AbiBoundary::emptyTokenOutput(owner) || deleter == nullptr || size > polyglue::abi::maxOwnedBufferBytes || (size != 0 && data == nullptr)) {
        return polyglue::Status::InvalidArgument;
    }

    return DataAbi::publish(scope, [=](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), data, size, deleter, cookie); }, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_lend(polyglue_token scope, uint8_t* data, uint64_t size, uint8_t writable, polyglue_token* owner) {
    if (!AbiBoundary::emptyTokenOutput(owner) || writable > 1 || (size != 0 && data == nullptr)) {
        return polyglue::Status::InvalidArgument;
    }

    return DataAbi::publish(scope, [=](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), data, size, writable == 1); }, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_revoke(polyglue_token owner) {
    return AbiBoundary::callRuntime(&Runtime::revokeData, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_slice(polyglue_token owner, uint64_t offset, uint64_t length, polyglue_token* slice) {
    if (!AbiBoundary::emptyTokenOutput(slice)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::deriveData, owner, offset, length, false, *slice);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_retain(polyglue_token owner, polyglue_token* retained) {
    if (!AbiBoundary::emptyTokenOutput(retained)) {
        return polyglue::Status::InvalidArgument;
    }

    return AbiBoundary::callRuntime(&Runtime::deriveData, owner, uint64_t{0}, uint64_t{0}, true, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_release(polyglue_token owner) {
    return AbiBoundary::callRuntime(&Runtime::releaseData, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_size(polyglue_token owner, uint64_t* size) {
    if (!AbiBoundary::aligned(size)) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::DataTicket ticket;
    const auto status = AbiBoundary::callRuntime(&Runtime::findData, owner, ticket);
    *size = status == polyglue::Status::Ok ? ticket.length : 0;
    return status;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_read(polyglue_token owner, polyglue_data_reader reader, void* cookie) {
    if (reader == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::DataTicket ticket;
    const auto status = AbiBoundary::callRuntime(&Runtime::beginDataAccess, owner, false, ticket);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    // The lease keeps the storage and range alive while the reader runs outside every runtime lock.
    const auto read = reader(cookie, polyglue::abi::BytesView{ticket.storage->data() + ticket.offset, ticket.length});
    Runtime::instance().endDataAccess(ticket, false);
    return read;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_write(polyglue_token owner, polyglue_data_writer writer, void* cookie) {
    if (writer == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::DataTicket ticket;
    const auto status = AbiBoundary::callRuntime(&Runtime::beginDataAccess, owner, true, ticket);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    const auto written = writer(cookie, polyglue::abi::MutableBytesView{ticket.storage->data() + ticket.offset, ticket.length});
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
