#include <polyglue/abi.h>
#include <polyglue/data.h>
#include <polyglue/executor.h>
#include <polyglue/stream.h>

#include <atomic>
#include <functional>
#include <new>
#include <string>
#include <vector>

#include "abi-helpers.hpp"

using polyglue::Runtime;
using polyglue::TicketKind;
using polyglue::abi::aligned;
using polyglue::abi::callRuntime;
using polyglue::abi::overlaps;

namespace {

polyglue_status validExecutor(const polyglue_executor* executor) noexcept {
    if (!aligned(executor) || executor->header.structSize != sizeof(*executor) || executor->isCurrent == nullptr || executor->submit == nullptr) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    return executor->header.abiVersion == POLYGLUE_ABI_VERSION ? POLYGLUE_OK : POLYGLUE_INCOMPATIBLE_ABI;
}

// Executor names are short lowercase identifiers, and the owner executor is always bound at attach.
polyglue_status executorName(polyglue_bytes_view name, std::string& key) noexcept {
    if (name.data == nullptr || name.size == 0 || name.size > POLYGLUE_MAX_EXECUTOR_NAME_BYTES) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    for (uint64_t index = 0; index < name.size; ++index) {
        const auto byte = name.data[index];
        const auto lower = byte >= 'a' && byte <= 'z';
        const auto tail = byte == '_' || byte == '-' || (byte >= '0' && byte <= '9');

        if (!lower && (index == 0 || !tail)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }
    }

    try {
        key.assign(reinterpret_cast<const char*>(name.data), static_cast<std::size_t>(name.size));
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return POLYGLUE_OK;
}

}  // namespace

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_open(polyglue_token* control) {
    if (!aligned(control)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *control = {};
    return callRuntime(&Runtime::open, *control);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_close(polyglue_token control) {
    return callRuntime(&Runtime::close, control);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_release(polyglue_token control) {
    return callRuntime(&Runtime::releaseContext, control);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_reference(polyglue_token ticket, polyglue_token* reference) {
    if (!aligned(reference)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *reference = {};
    return callRuntime(&Runtime::referenceContext, ticket, *reference);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_reference_release(polyglue_token reference) {
    return callRuntime(&Runtime::releaseReference, reference);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_await_closed(polyglue_token control, uint64_t timeoutMilliseconds) {
    return callRuntime(&Runtime::awaitContext, control, timeoutMilliseconds);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_attach(polyglue_token scope, const polyglue_executor* owner, polyglue_token* attachment) {
    if (!aligned(attachment)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *attachment = {};
    const auto valid = validExecutor(owner);

    if (valid != POLYGLUE_OK) {
        return valid;
    }

    return callRuntime(&Runtime::attach, scope, *owner, *attachment);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_bind_executor(polyglue_token attachment, polyglue_bytes_view name, const polyglue_executor* executor) {
    std::string key;
    const auto named = executorName(name, key);

    if (named != POLYGLUE_OK) {
        return named;
    }

    const auto valid = validExecutor(executor);

    if (valid != POLYGLUE_OK) {
        return valid;
    }

    return callRuntime(&Runtime::bindExecutor, attachment, key, *executor);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_is_current(polyglue_token attachment, polyglue_bytes_view name, uint8_t* current) {
    if (current == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *current = 0;
    std::string key;
    const auto named = executorName(name, key);

    if (named != POLYGLUE_OK) {
        return named;
    }

    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = callRuntime(&Runtime::resolveExecutor, attachment, key, executor);

    if (status != POLYGLUE_OK) {
        return status;
    }

    *current = executor->isCurrent() ? 1 : 0;
    return POLYGLUE_OK;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_submit(polyglue_token attachment, polyglue_bytes_view name, polyglue_task task) {
    if (task.run == nullptr || task.abandon == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    std::string key;
    const auto named = executorName(name, key);

    if (named != POLYGLUE_OK) {
        return named;
    }

    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = callRuntime(&Runtime::resolveExecutor, attachment, key, executor);

    if (status != POLYGLUE_OK) {
        return status;
    }

    // A rejected task stays with the caller, so any scheduler failure maps to one rejection status.
    return executor->submit(task) == POLYGLUE_OK ? POLYGLUE_OK : POLYGLUE_SCHEDULER_REJECTED;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_close(polyglue_token attachment) {
    return callRuntime(&Runtime::closeAttachment, attachment);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_await_closed(polyglue_token attachment, uint64_t timeoutMilliseconds) {
    return callRuntime(&Runtime::awaitAttachment, attachment, timeoutMilliseconds);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_release(polyglue_token attachment) {
    return callRuntime(&Runtime::releaseAttachment, attachment);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_create(polyglue_token scope, const polyglue_provider_descriptor* descriptor, polyglue_token* owner) {
    if (!aligned(owner) || overlaps(owner, sizeof(*owner), descriptor, sizeof(*descriptor))) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!aligned(descriptor) || descriptor->header.structSize != sizeof(*descriptor) || !aligned(descriptor->table) || descriptor->table->structSize < sizeof(polyglue_abi_header) || descriptor->destroy == nullptr) {
        *owner = {};
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    if (descriptor->viewCount > POLYGLUE_PROVIDER_MAX_VIEWS || (descriptor->viewCount != 0 && !aligned(descriptor->views))) {
        *owner = {};
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    for (std::uint32_t index = 0; index < descriptor->viewCount; ++index) {
        const auto* table = descriptor->views[index].table;

        if (!aligned(table) || table->structSize < sizeof(polyglue_abi_header)) {
            *owner = {};
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        if (table->abiVersion != POLYGLUE_ABI_VERSION) {
            *owner = {};
            return POLYGLUE_INCOMPATIBLE_ABI;
        }
    }

    if (overlaps(owner, sizeof(*owner), descriptor->table, descriptor->table->structSize)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *owner = {};

    if (descriptor->header.abiVersion != POLYGLUE_ABI_VERSION || descriptor->table->abiVersion != POLYGLUE_ABI_VERSION) {
        return POLYGLUE_INCOMPATIBLE_ABI;
    }

    return callRuntime(&Runtime::create, scope, *descriptor, *owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_retain(polyglue_token owner, polyglue_token* retained) {
    if (!aligned(retained)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *retained = {};
    return callRuntime(&Runtime::retain, owner, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_release(polyglue_token owner) {
    return callRuntime(&Runtime::retire, owner, TicketKind::provider);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_lease(polyglue_token owner, uint32_t flags, polyglue_token* lease) {
    if (!aligned(lease) || flags > POLYGLUE_LEASE_ONE_SHOT) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *lease = {};
    return callRuntime(&Runtime::lease, owner, flags, *lease);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_revoke(polyglue_token lease) {
    return callRuntime(&Runtime::retire, lease, TicketKind::lease);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_enter(polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize, polyglue_provider_call* call) {
    if (!aligned(call)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *call = {};
    return callRuntime(&Runtime::enter, owner, contract, tableSize, *call);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_supports(polyglue_token owner, polyglue_contract_id contract, uint32_t tableSize) {
    return callRuntime(&Runtime::supports, owner, contract, tableSize);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_leave(polyglue_token pin) {
    return callRuntime(&Runtime::retire, pin, TicketKind::invocation);
}

namespace {

template <typename Operation>
polyglue_status withStream(polyglue_token token, TicketKind kind, Operation operation) noexcept {
    std::shared_ptr<polyglue::Stream> stream;
    const auto status = callRuntime(&Runtime::findStream, token, kind, stream);

    if (status != POLYGLUE_OK) {
        return status;
    }

    try {
        return operation(*stream);
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

bool emptyOutput(const polyglue_token* output) noexcept {
    return polyglue::abi::emptyTokenOutput(output);
}

}  // namespace

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_create(polyglue_token scope, uint32_t capacity, polyglue_token* producer, polyglue_token* source) {
    if (!emptyOutput(producer) || !emptyOutput(source) || producer == source || capacity == 0 || capacity > POLYGLUE_STREAM_MAX_CAPACITY) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::createStream, scope, capacity, *producer, *source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_subscribe(polyglue_token source, polyglue_token* subscription) {
    if (!emptyOutput(subscription)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::subscribeStream, source, *subscription);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_request(polyglue_token subscription, uint64_t count) {
    if (count == 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return withStream(subscription, TicketKind::streamSubscription, [count](polyglue::Stream& stream) { return stream.request(count); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_watch(polyglue_token subscription, polyglue_notification* notification) {
    if (!polyglue::abi::validNotification(notification)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return withStream(subscription, TicketKind::streamSubscription, [notification](polyglue::Stream& stream) { return stream.watchConsumer(*notification); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_take(polyglue_token subscription, polyglue_stream_event* event) {
    if (!aligned(event)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *event = {};
    return withStream(subscription, TicketKind::streamSubscription, [event](polyglue::Stream& stream) { return stream.take(*event); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_cancel(polyglue_token subscription) {
    return withStream(subscription, TicketKind::streamSubscription, [](polyglue::Stream& stream) { return stream.cancel(); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_offer(polyglue_token producer, polyglue_async_payload* item) {
    if (!aligned(item) || (item->data != nullptr && item->destroy == nullptr)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return withStream(producer, TicketKind::streamProducer, [item](polyglue::Stream& stream) { return stream.offer(*item); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_producer_watch(polyglue_token producer, polyglue_notification* notification) {
    if (!polyglue::abi::validNotification(notification)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return withStream(producer, TicketKind::streamProducer, [notification](polyglue::Stream& stream) { return stream.watchProducer(*notification); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_end(polyglue_token producer, polyglue_status status) {
    if (status > POLYGLUE_STATUS_LAST || status == POLYGLUE_NOT_READY || status == POLYGLUE_DRAIN_PENDING) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return withStream(producer, TicketKind::streamProducer, [status](polyglue::Stream& stream) { return stream.end(status); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_release(polyglue_token ticket) {
    return callRuntime(&Runtime::releaseStream, ticket);
}

namespace {

std::atomic<uint64_t> dataCopies{0};
std::atomic<uint64_t> dataCopiedBytes{0};

polyglue_status publishData(polyglue_token scope, const std::function<std::shared_ptr<polyglue::DataStorage>(std::shared_ptr<polyglue::Context>)>& build, polyglue_token* owner) noexcept {
    std::shared_ptr<polyglue::Context> context;
    auto status = callRuntime(&Runtime::admitData, scope, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    std::shared_ptr<polyglue::DataStorage> storage;

    try {
        storage = build(std::move(context));
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return callRuntime(&Runtime::createData, scope, std::move(storage), *owner);
}

}  // namespace

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_allocate(polyglue_token scope, uint64_t size, polyglue_token* owner) {
    if (!emptyOutput(owner) || size > POLYGLUE_MAX_OWNED_BUFFER_BYTES) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return publishData(scope, [size](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::vector<uint8_t>(static_cast<std::size_t>(size))); }, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_copy(polyglue_token scope, polyglue_bytes_view bytes, polyglue_token* owner) {
    if (!emptyOutput(owner) || bytes.size > POLYGLUE_MAX_OWNED_BUFFER_BYTES || (bytes.size != 0 && bytes.data == nullptr)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto status = publishData(scope, [bytes](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::vector<uint8_t>(bytes.data, bytes.data + bytes.size)); }, owner);

    if (status == POLYGLUE_OK) {
        dataCopies.fetch_add(1, std::memory_order_relaxed);
        dataCopiedBytes.fetch_add(bytes.size, std::memory_order_relaxed);
    }

    return status;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_adopt(polyglue_token scope, uint8_t* data, uint64_t size, polyglue_data_deleter deleter, void* cookie, polyglue_token* owner) {
    if (!emptyOutput(owner) || deleter == nullptr || size > POLYGLUE_MAX_OWNED_BUFFER_BYTES || (size != 0 && data == nullptr)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return publishData(scope, [=](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), data, size, deleter, cookie); }, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_slice(polyglue_token owner, uint64_t offset, uint64_t length, polyglue_token* slice) {
    if (!emptyOutput(slice)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::deriveData, owner, offset, length, false, *slice);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_retain(polyglue_token owner, polyglue_token* retained) {
    if (!emptyOutput(retained)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return callRuntime(&Runtime::deriveData, owner, uint64_t{0}, uint64_t{0}, true, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_release(polyglue_token owner) {
    return callRuntime(&Runtime::releaseData, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_size(polyglue_token owner, uint64_t* size) {
    if (!aligned(size)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue::DataTicket ticket;
    const auto status = callRuntime(&Runtime::findData, owner, ticket);
    *size = status == POLYGLUE_OK ? ticket.length : 0;
    return status;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_read(polyglue_token owner, polyglue_data_reader reader, void* cookie) {
    if (reader == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue::DataTicket ticket;
    const auto status = callRuntime(&Runtime::beginDataAccess, owner, false, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    // The lease keeps the storage and range alive while the reader runs outside every runtime lock.
    const auto read = reader(cookie, polyglue_bytes_view{ticket.storage->data() + ticket.offset, ticket.length});
    Runtime::instance().endDataAccess(ticket, false);
    return read;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_write(polyglue_token owner, polyglue_data_writer writer, void* cookie) {
    if (writer == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue::DataTicket ticket;
    const auto status = callRuntime(&Runtime::beginDataAccess, owner, true, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto written = writer(cookie, polyglue_mutable_bytes_view{ticket.storage->data() + ticket.offset, ticket.length});
    Runtime::instance().endDataAccess(ticket, true);
    return written;
}

extern "C" void POLYGLUE_CALL polyglue_data_copy_count(uint64_t* copies, uint64_t* bytes) {
    if (copies != nullptr) {
        *copies = dataCopies.load(std::memory_order_relaxed);
    }

    if (bytes != nullptr) {
        *bytes = dataCopiedBytes.load(std::memory_order_relaxed);
    }
}
