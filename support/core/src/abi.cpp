#include <polyglue/abi.h>
#include <polyglue/executor.h>
#include <polyglue/data.h>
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
using polyglue::abi::call_runtime;
using polyglue::abi::overlaps;

namespace {

polyglue_status valid_executor(const polyglue_executor* executor) noexcept {
    if (!aligned(executor) || executor->header.struct_size != sizeof(*executor) || executor->is_current == nullptr || executor->submit == nullptr) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    return executor->header.abi_version == POLYGLUE_ABI_VERSION ? POLYGLUE_OK : POLYGLUE_INCOMPATIBLE_ABI;
}

// Executor names are short lowercase identifiers, and the owner executor is always bound at attach.
polyglue_status executor_name(polyglue_bytes_view name, std::string& key) noexcept {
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
    return call_runtime(&Runtime::open, *control);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_close(polyglue_token control) {
    return call_runtime(&Runtime::close, control);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_release(polyglue_token control) {
    return call_runtime(&Runtime::release_context, control);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_reference(polyglue_token ticket, polyglue_token* reference) {
    if (!aligned(reference)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *reference = {};
    return call_runtime(&Runtime::reference_context, ticket, *reference);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_reference_release(polyglue_token reference) {
    return call_runtime(&Runtime::release_reference, reference);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_await_closed(polyglue_token control, uint64_t timeout_milliseconds) {
    return call_runtime(&Runtime::await_context, control, timeout_milliseconds);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_context_attach(polyglue_token scope, const polyglue_executor* owner, polyglue_token* attachment) {
    if (!aligned(attachment)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *attachment = {};
    const auto valid = valid_executor(owner);

    if (valid != POLYGLUE_OK) {
        return valid;
    }

    return call_runtime(&Runtime::attach, scope, *owner, *attachment);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_bind_executor(polyglue_token attachment, polyglue_bytes_view name, const polyglue_executor* executor) {
    std::string key;
    const auto named = executor_name(name, key);

    if (named != POLYGLUE_OK) {
        return named;
    }

    const auto valid = valid_executor(executor);

    if (valid != POLYGLUE_OK) {
        return valid;
    }

    return call_runtime(&Runtime::bind_executor, attachment, key, *executor);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_is_current(polyglue_token attachment, polyglue_bytes_view name, uint8_t* current) {
    if (current == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *current = 0;
    std::string key;
    const auto named = executor_name(name, key);

    if (named != POLYGLUE_OK) {
        return named;
    }

    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = call_runtime(&Runtime::resolve_executor, attachment, key, executor);

    if (status != POLYGLUE_OK) {
        return status;
    }

    *current = executor->is_current() ? 1 : 0;
    return POLYGLUE_OK;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_submit(polyglue_token attachment, polyglue_bytes_view name, polyglue_task task) {
    if (task.run == nullptr || task.abandon == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    std::string key;
    const auto named = executor_name(name, key);

    if (named != POLYGLUE_OK) {
        return named;
    }

    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = call_runtime(&Runtime::resolve_executor, attachment, key, executor);

    if (status != POLYGLUE_OK) {
        return status;
    }

    // A rejected task stays with the caller, so any scheduler failure maps to one rejection status.
    return executor->submit(task) == POLYGLUE_OK ? POLYGLUE_OK : POLYGLUE_SCHEDULER_REJECTED;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_close(polyglue_token attachment) {
    return call_runtime(&Runtime::close_attachment, attachment);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_await_closed(polyglue_token attachment, uint64_t timeout_milliseconds) {
    return call_runtime(&Runtime::await_attachment, attachment, timeout_milliseconds);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_attachment_release(polyglue_token attachment) {
    return call_runtime(&Runtime::release_attachment, attachment);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_create(polyglue_token scope, const polyglue_provider_descriptor* descriptor, polyglue_token* owner) {
    if (!aligned(owner) || overlaps(owner, sizeof(*owner), descriptor, sizeof(*descriptor))) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!aligned(descriptor) || descriptor->header.struct_size != sizeof(*descriptor) || !aligned(descriptor->table) || descriptor->table->struct_size < sizeof(polyglue_abi_header) || descriptor->destroy == nullptr) {
        *owner = {};
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    if (descriptor->view_count > POLYGLUE_PROVIDER_MAX_VIEWS || (descriptor->view_count != 0 && !aligned(descriptor->views))) {
        *owner = {};
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    for (std::uint32_t index = 0; index < descriptor->view_count; ++index) {
        const auto* table = descriptor->views[index].table;

        if (!aligned(table) || table->struct_size < sizeof(polyglue_abi_header)) {
            *owner = {};
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        if (table->abi_version != POLYGLUE_ABI_VERSION) {
            *owner = {};
            return POLYGLUE_INCOMPATIBLE_ABI;
        }
    }

    if (overlaps(owner, sizeof(*owner), descriptor->table, descriptor->table->struct_size)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *owner = {};

    if (descriptor->header.abi_version != POLYGLUE_ABI_VERSION || descriptor->table->abi_version != POLYGLUE_ABI_VERSION) {
        return POLYGLUE_INCOMPATIBLE_ABI;
    }

    return call_runtime(&Runtime::create, scope, *descriptor, *owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_retain(polyglue_token owner, polyglue_token* retained) {
    if (!aligned(retained)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *retained = {};
    return call_runtime(&Runtime::retain, owner, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_release(polyglue_token owner) {
    return call_runtime(&Runtime::retire, owner, TicketKind::provider);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_lease(polyglue_token owner, uint32_t flags, polyglue_token* lease) {
    if (!aligned(lease) || flags > POLYGLUE_LEASE_ONE_SHOT) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *lease = {};
    return call_runtime(&Runtime::lease, owner, flags, *lease);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_revoke(polyglue_token lease) {
    return call_runtime(&Runtime::retire, lease, TicketKind::lease);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_enter(polyglue_token owner, polyglue_contract_id contract, uint32_t table_size, polyglue_provider_call* call) {
    if (!aligned(call)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *call = {};
    return call_runtime(&Runtime::enter, owner, contract, table_size, *call);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_supports(polyglue_token owner, polyglue_contract_id contract, uint32_t table_size) {
    return call_runtime(&Runtime::supports, owner, contract, table_size);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_provider_leave(polyglue_token pin) {
    return call_runtime(&Runtime::retire, pin, TicketKind::invocation);
}

namespace {

template <typename Operation>
polyglue_status with_stream(polyglue_token token, TicketKind kind, Operation operation) noexcept {
    std::shared_ptr<polyglue::Stream> stream;
    const auto status = call_runtime(&Runtime::find_stream, token, kind, stream);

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

bool empty_output(const polyglue_token* output) noexcept {
    return polyglue::abi::empty_token_output(output);
}

}  // namespace

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_create(polyglue_token scope, uint32_t capacity, polyglue_token* producer, polyglue_token* source) {
    if (!empty_output(producer) || !empty_output(source) || producer == source || capacity == 0 || capacity > POLYGLUE_STREAM_MAX_CAPACITY) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::create_stream, scope, capacity, *producer, *source);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_subscribe(polyglue_token source, polyglue_token* subscription) {
    if (!empty_output(subscription)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::subscribe_stream, source, *subscription);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_request(polyglue_token subscription, uint64_t count) {
    if (count == 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return with_stream(subscription, TicketKind::stream_subscription, [count](polyglue::Stream& stream) { return stream.request(count); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_watch(polyglue_token subscription, polyglue_notification* notification) {
    if (!polyglue::abi::valid_notification(notification)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return with_stream(subscription, TicketKind::stream_subscription, [notification](polyglue::Stream& stream) { return stream.watch_consumer(*notification); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_take(polyglue_token subscription, polyglue_stream_event* event) {
    if (!aligned(event)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *event = {};
    return with_stream(subscription, TicketKind::stream_subscription, [event](polyglue::Stream& stream) { return stream.take(*event); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_cancel(polyglue_token subscription) {
    return with_stream(subscription, TicketKind::stream_subscription, [](polyglue::Stream& stream) { return stream.cancel(); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_offer(polyglue_token producer, polyglue_async_payload* item) {
    if (!aligned(item) || (item->data != nullptr && item->destroy == nullptr)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return with_stream(producer, TicketKind::stream_producer, [item](polyglue::Stream& stream) { return stream.offer(*item); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_producer_watch(polyglue_token producer, polyglue_notification* notification) {
    if (!polyglue::abi::valid_notification(notification)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return with_stream(producer, TicketKind::stream_producer, [notification](polyglue::Stream& stream) { return stream.watch_producer(*notification); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_end(polyglue_token producer, polyglue_status status) {
    if (status > POLYGLUE_STATUS_LAST || status == POLYGLUE_NOT_READY || status == POLYGLUE_DRAIN_PENDING) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return with_stream(producer, TicketKind::stream_producer, [status](polyglue::Stream& stream) { return stream.end(status); });
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_stream_release(polyglue_token ticket) {
    return call_runtime(&Runtime::release_stream, ticket);
}

namespace {

std::atomic<uint64_t> data_copies{0};
std::atomic<uint64_t> data_copied_bytes{0};

polyglue_status publish_data(polyglue_token scope, const std::function<std::shared_ptr<polyglue::DataStorage>(std::shared_ptr<polyglue::Context>)>& build, polyglue_token* owner) noexcept {
    std::shared_ptr<polyglue::Context> context;
    auto status = call_runtime(&Runtime::admit_data, scope, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    std::shared_ptr<polyglue::DataStorage> storage;

    try {
        storage = build(std::move(context));
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return call_runtime(&Runtime::create_data, scope, std::move(storage), *owner);
}

}  // namespace

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_allocate(polyglue_token scope, uint64_t size, polyglue_token* owner) {
    if (!empty_output(owner) || size > POLYGLUE_MAX_OWNED_BUFFER_BYTES) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return publish_data(scope, [size](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::vector<uint8_t>(static_cast<std::size_t>(size))); }, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_copy(polyglue_token scope, polyglue_bytes_view bytes, polyglue_token* owner) {
    if (!empty_output(owner) || bytes.size > POLYGLUE_MAX_OWNED_BUFFER_BYTES || (bytes.size != 0 && bytes.data == nullptr)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto status = publish_data(scope, [bytes](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::vector<uint8_t>(bytes.data, bytes.data + bytes.size)); }, owner);

    if (status == POLYGLUE_OK) {
        data_copies.fetch_add(1, std::memory_order_relaxed);
        data_copied_bytes.fetch_add(bytes.size, std::memory_order_relaxed);
    }

    return status;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_adopt(polyglue_token scope, uint8_t* data, uint64_t size, polyglue_data_deleter deleter, void* cookie, polyglue_token* owner) {
    if (!empty_output(owner) || deleter == nullptr || size > POLYGLUE_MAX_OWNED_BUFFER_BYTES || (size != 0 && data == nullptr)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return publish_data(scope, [=](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), data, size, deleter, cookie); }, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_slice(polyglue_token owner, uint64_t offset, uint64_t length, polyglue_token* slice) {
    if (!empty_output(slice)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::derive_data, owner, offset, length, false, *slice);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_retain(polyglue_token owner, polyglue_token* retained) {
    if (!empty_output(retained)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::derive_data, owner, uint64_t{0}, uint64_t{0}, true, *retained);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_release(polyglue_token owner) {
    return call_runtime(&Runtime::release_data, owner);
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_size(polyglue_token owner, uint64_t* size) {
    if (!aligned(size)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue::DataTicket ticket;
    const auto status = call_runtime(&Runtime::find_data, owner, ticket);
    *size = status == POLYGLUE_OK ? ticket.length : 0;
    return status;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_read(polyglue_token owner, polyglue_data_reader reader, void* cookie) {
    if (reader == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue::DataTicket ticket;
    const auto status = call_runtime(&Runtime::begin_data_access, owner, false, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    // The lease keeps the storage and range alive while the reader runs outside every runtime lock.
    const auto read = reader(cookie, polyglue_bytes_view{ticket.storage->data() + ticket.offset, ticket.length});
    Runtime::instance().end_data_access(ticket, false);
    return read;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_data_write(polyglue_token owner, polyglue_data_writer writer, void* cookie) {
    if (writer == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue::DataTicket ticket;
    const auto status = call_runtime(&Runtime::begin_data_access, owner, true, ticket);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto written = writer(cookie, polyglue_mutable_bytes_view{ticket.storage->data() + ticket.offset, ticket.length});
    Runtime::instance().end_data_access(ticket, true);
    return written;
}

extern "C" void POLYGLUE_CALL polyglue_data_copy_count(uint64_t* copies, uint64_t* bytes) {
    if (copies != nullptr) {
        *copies = data_copies.load(std::memory_order_relaxed);
    }

    if (bytes != nullptr) {
        *bytes = data_copied_bytes.load(std::memory_order_relaxed);
    }
}
