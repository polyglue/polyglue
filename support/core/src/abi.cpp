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

pg_status valid_executor(const pg_executor* executor) noexcept {
    if (!aligned(executor) || executor->header.struct_size != sizeof(*executor) || executor->is_current == nullptr || executor->submit == nullptr) {
        return PG_INVALID_DESCRIPTOR;
    }

    return executor->header.abi_version == PG_ABI_VERSION ? PG_OK : PG_INCOMPATIBLE_ABI;
}

// Executor names are short lowercase identifiers, and the owner executor is always bound at attach.
pg_status executor_name(pg_bytes_view name, std::string& key) noexcept {
    if (name.data == nullptr || name.size == 0 || name.size > PG_MAX_EXECUTOR_NAME_BYTES) {
        return PG_INVALID_ARGUMENT;
    }

    for (uint64_t index = 0; index < name.size; ++index) {
        const auto byte = name.data[index];
        const auto lower = byte >= 'a' && byte <= 'z';
        const auto tail = byte == '_' || byte == '-' || (byte >= '0' && byte <= '9');

        if (!lower && (index == 0 || !tail)) {
            return PG_INVALID_ARGUMENT;
        }
    }

    try {
        key.assign(reinterpret_cast<const char*>(name.data), static_cast<std::size_t>(name.size));
    } catch (const std::bad_alloc&) {
        return PG_RESOURCE_EXHAUSTED;
    }

    return PG_OK;
}

}  // namespace

extern "C" pg_status PG_CALL pg_context_open(pg_token* control) {
    if (!aligned(control)) {
        return PG_INVALID_ARGUMENT;
    }

    *control = {};
    return call_runtime(&Runtime::open, *control);
}

extern "C" pg_status PG_CALL pg_context_close(pg_token control) {
    return call_runtime(&Runtime::close, control);
}

extern "C" pg_status PG_CALL pg_context_release(pg_token control) {
    return call_runtime(&Runtime::release_context, control);
}

extern "C" pg_status PG_CALL pg_context_reference(pg_token ticket, pg_token* reference) {
    if (!aligned(reference)) {
        return PG_INVALID_ARGUMENT;
    }

    *reference = {};
    return call_runtime(&Runtime::reference_context, ticket, *reference);
}

extern "C" pg_status PG_CALL pg_context_reference_release(pg_token reference) {
    return call_runtime(&Runtime::release_reference, reference);
}

extern "C" pg_status PG_CALL pg_context_await_closed(pg_token control, uint64_t timeout_milliseconds) {
    return call_runtime(&Runtime::await_context, control, timeout_milliseconds);
}

extern "C" pg_status PG_CALL pg_context_attach(pg_token scope, const pg_executor* owner, pg_token* attachment) {
    if (!aligned(attachment)) {
        return PG_INVALID_ARGUMENT;
    }

    *attachment = {};
    const auto valid = valid_executor(owner);

    if (valid != PG_OK) {
        return valid;
    }

    return call_runtime(&Runtime::attach, scope, *owner, *attachment);
}

extern "C" pg_status PG_CALL pg_attachment_bind_executor(pg_token attachment, pg_bytes_view name, const pg_executor* executor) {
    std::string key;
    const auto named = executor_name(name, key);

    if (named != PG_OK) {
        return named;
    }

    const auto valid = valid_executor(executor);

    if (valid != PG_OK) {
        return valid;
    }

    return call_runtime(&Runtime::bind_executor, attachment, key, *executor);
}

extern "C" pg_status PG_CALL pg_attachment_is_current(pg_token attachment, pg_bytes_view name, uint8_t* current) {
    if (current == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    *current = 0;
    std::string key;
    const auto named = executor_name(name, key);

    if (named != PG_OK) {
        return named;
    }

    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = call_runtime(&Runtime::resolve_executor, attachment, key, executor);

    if (status != PG_OK) {
        return status;
    }

    *current = executor->is_current() ? 1 : 0;
    return PG_OK;
}

extern "C" pg_status PG_CALL pg_attachment_submit(pg_token attachment, pg_bytes_view name, pg_task task) {
    if (task.run == nullptr || task.abandon == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    std::string key;
    const auto named = executor_name(name, key);

    if (named != PG_OK) {
        return named;
    }

    std::shared_ptr<polyglue::ExecutorBinding> executor;
    const auto status = call_runtime(&Runtime::resolve_executor, attachment, key, executor);

    if (status != PG_OK) {
        return status;
    }

    // A rejected task stays with the caller, so any scheduler failure maps to one rejection status.
    return executor->submit(task) == PG_OK ? PG_OK : PG_SCHEDULER_REJECTED;
}

extern "C" pg_status PG_CALL pg_attachment_close(pg_token attachment) {
    return call_runtime(&Runtime::close_attachment, attachment);
}

extern "C" pg_status PG_CALL pg_attachment_await_closed(pg_token attachment, uint64_t timeout_milliseconds) {
    return call_runtime(&Runtime::await_attachment, attachment, timeout_milliseconds);
}

extern "C" pg_status PG_CALL pg_attachment_release(pg_token attachment) {
    return call_runtime(&Runtime::release_attachment, attachment);
}

extern "C" pg_status PG_CALL pg_provider_create(pg_token scope, const pg_provider_descriptor* descriptor, pg_token* owner) {
    if (!aligned(owner) || overlaps(owner, sizeof(*owner), descriptor, sizeof(*descriptor))) {
        return PG_INVALID_ARGUMENT;
    }

    if (!aligned(descriptor) || descriptor->header.struct_size != sizeof(*descriptor) || !aligned(descriptor->table) || descriptor->table->struct_size < sizeof(pg_abi_header) || descriptor->destroy == nullptr) {
        *owner = {};
        return PG_INVALID_DESCRIPTOR;
    }

    if (descriptor->view_count > PG_PROVIDER_MAX_VIEWS || (descriptor->view_count != 0 && !aligned(descriptor->views))) {
        *owner = {};
        return PG_INVALID_DESCRIPTOR;
    }

    for (std::uint32_t index = 0; index < descriptor->view_count; ++index) {
        const auto* table = descriptor->views[index].table;

        if (!aligned(table) || table->struct_size < sizeof(pg_abi_header)) {
            *owner = {};
            return PG_INVALID_DESCRIPTOR;
        }

        if (table->abi_version != PG_ABI_VERSION) {
            *owner = {};
            return PG_INCOMPATIBLE_ABI;
        }
    }

    if (overlaps(owner, sizeof(*owner), descriptor->table, descriptor->table->struct_size)) {
        return PG_INVALID_ARGUMENT;
    }

    *owner = {};

    if (descriptor->header.abi_version != PG_ABI_VERSION || descriptor->table->abi_version != PG_ABI_VERSION) {
        return PG_INCOMPATIBLE_ABI;
    }

    return call_runtime(&Runtime::create, scope, *descriptor, *owner);
}

extern "C" pg_status PG_CALL pg_provider_retain(pg_token owner, pg_token* retained) {
    if (!aligned(retained)) {
        return PG_INVALID_ARGUMENT;
    }

    *retained = {};
    return call_runtime(&Runtime::retain, owner, *retained);
}

extern "C" pg_status PG_CALL pg_provider_release(pg_token owner) {
    return call_runtime(&Runtime::retire, owner, TicketKind::provider);
}

extern "C" pg_status PG_CALL pg_provider_lease(pg_token owner, uint32_t flags, pg_token* lease) {
    if (!aligned(lease) || flags > PG_LEASE_ONE_SHOT) {
        return PG_INVALID_ARGUMENT;
    }

    *lease = {};
    return call_runtime(&Runtime::lease, owner, flags, *lease);
}

extern "C" pg_status PG_CALL pg_provider_revoke(pg_token lease) {
    return call_runtime(&Runtime::retire, lease, TicketKind::lease);
}

extern "C" pg_status PG_CALL pg_provider_enter(pg_token owner, pg_contract_id contract, uint32_t table_size, pg_provider_call* call) {
    if (!aligned(call)) {
        return PG_INVALID_ARGUMENT;
    }

    *call = {};
    return call_runtime(&Runtime::enter, owner, contract, table_size, *call);
}

extern "C" pg_status PG_CALL pg_provider_supports(pg_token owner, pg_contract_id contract, uint32_t table_size) {
    return call_runtime(&Runtime::supports, owner, contract, table_size);
}

extern "C" pg_status PG_CALL pg_provider_leave(pg_token pin) {
    return call_runtime(&Runtime::retire, pin, TicketKind::invocation);
}

namespace {

template <typename Operation>
pg_status with_stream(pg_token token, TicketKind kind, Operation operation) noexcept {
    std::shared_ptr<polyglue::Stream> stream;
    const auto status = call_runtime(&Runtime::find_stream, token, kind, stream);

    if (status != PG_OK) {
        return status;
    }

    try {
        return operation(*stream);
    } catch (const std::bad_alloc&) {
        return PG_RESOURCE_EXHAUSTED;
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}

bool empty_output(const pg_token* output) noexcept {
    return polyglue::abi::empty_token_output(output);
}

}  // namespace

extern "C" pg_status PG_CALL pg_stream_create(pg_token scope, uint32_t capacity, pg_token* producer, pg_token* source) {
    if (!empty_output(producer) || !empty_output(source) || producer == source || capacity == 0 || capacity > PG_STREAM_MAX_CAPACITY) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::create_stream, scope, capacity, *producer, *source);
}

extern "C" pg_status PG_CALL pg_stream_subscribe(pg_token source, pg_token* subscription) {
    if (!empty_output(subscription)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::subscribe_stream, source, *subscription);
}

extern "C" pg_status PG_CALL pg_stream_request(pg_token subscription, uint64_t count) {
    if (count == 0) {
        return PG_INVALID_ARGUMENT;
    }

    return with_stream(subscription, TicketKind::stream_subscription, [count](polyglue::Stream& stream) { return stream.request(count); });
}

extern "C" pg_status PG_CALL pg_stream_watch(pg_token subscription, pg_notification* notification) {
    if (!polyglue::abi::valid_notification(notification)) {
        return PG_INVALID_ARGUMENT;
    }

    return with_stream(subscription, TicketKind::stream_subscription, [notification](polyglue::Stream& stream) { return stream.watch_consumer(*notification); });
}

extern "C" pg_status PG_CALL pg_stream_take(pg_token subscription, pg_stream_event* event) {
    if (!aligned(event)) {
        return PG_INVALID_ARGUMENT;
    }

    *event = {};
    return with_stream(subscription, TicketKind::stream_subscription, [event](polyglue::Stream& stream) { return stream.take(*event); });
}

extern "C" pg_status PG_CALL pg_stream_cancel(pg_token subscription) {
    return with_stream(subscription, TicketKind::stream_subscription, [](polyglue::Stream& stream) { return stream.cancel(); });
}

extern "C" pg_status PG_CALL pg_stream_offer(pg_token producer, pg_async_payload* item) {
    if (!aligned(item) || (item->data != nullptr && item->destroy == nullptr)) {
        return PG_INVALID_ARGUMENT;
    }

    return with_stream(producer, TicketKind::stream_producer, [item](polyglue::Stream& stream) { return stream.offer(*item); });
}

extern "C" pg_status PG_CALL pg_stream_producer_watch(pg_token producer, pg_notification* notification) {
    if (!polyglue::abi::valid_notification(notification)) {
        return PG_INVALID_ARGUMENT;
    }

    return with_stream(producer, TicketKind::stream_producer, [notification](polyglue::Stream& stream) { return stream.watch_producer(*notification); });
}

extern "C" pg_status PG_CALL pg_stream_end(pg_token producer, pg_status status) {
    if (status > PG_STATUS_LAST || status == PG_NOT_READY || status == PG_DRAIN_PENDING) {
        return PG_INVALID_ARGUMENT;
    }

    return with_stream(producer, TicketKind::stream_producer, [status](polyglue::Stream& stream) { return stream.end(status); });
}

extern "C" pg_status PG_CALL pg_stream_release(pg_token ticket) {
    return call_runtime(&Runtime::release_stream, ticket);
}

namespace {

std::atomic<uint64_t> data_copies{0};
std::atomic<uint64_t> data_copied_bytes{0};

pg_status publish_data(pg_token scope, const std::function<std::shared_ptr<polyglue::DataStorage>(std::shared_ptr<polyglue::Context>)>& build, pg_token* owner) noexcept {
    std::shared_ptr<polyglue::Context> context;
    auto status = call_runtime(&Runtime::admit_data, scope, context);

    if (status != PG_OK) {
        return status;
    }

    std::shared_ptr<polyglue::DataStorage> storage;

    try {
        storage = build(std::move(context));
    } catch (const std::bad_alloc&) {
        return PG_RESOURCE_EXHAUSTED;
    }

    return call_runtime(&Runtime::create_data, scope, std::move(storage), *owner);
}

}  // namespace

extern "C" pg_status PG_CALL pg_data_allocate(pg_token scope, uint64_t size, pg_token* owner) {
    if (!empty_output(owner) || size > PG_MAX_OWNED_BUFFER_BYTES) {
        return PG_INVALID_ARGUMENT;
    }

    return publish_data(scope, [size](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::vector<uint8_t>(static_cast<std::size_t>(size))); }, owner);
}

extern "C" pg_status PG_CALL pg_data_copy(pg_token scope, pg_bytes_view bytes, pg_token* owner) {
    if (!empty_output(owner) || bytes.size > PG_MAX_OWNED_BUFFER_BYTES || (bytes.size != 0 && bytes.data == nullptr)) {
        return PG_INVALID_ARGUMENT;
    }

    const auto status = publish_data(scope, [bytes](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), std::vector<uint8_t>(bytes.data, bytes.data + bytes.size)); }, owner);

    if (status == PG_OK) {
        data_copies.fetch_add(1, std::memory_order_relaxed);
        data_copied_bytes.fetch_add(bytes.size, std::memory_order_relaxed);
    }

    return status;
}

extern "C" pg_status PG_CALL pg_data_adopt(pg_token scope, uint8_t* data, uint64_t size, pg_data_deleter deleter, void* cookie, pg_token* owner) {
    if (!empty_output(owner) || deleter == nullptr || size > PG_MAX_OWNED_BUFFER_BYTES || (size != 0 && data == nullptr)) {
        return PG_INVALID_ARGUMENT;
    }

    return publish_data(scope, [=](std::shared_ptr<polyglue::Context> context) { return std::make_shared<polyglue::DataStorage>(std::move(context), data, size, deleter, cookie); }, owner);
}

extern "C" pg_status PG_CALL pg_data_slice(pg_token owner, uint64_t offset, uint64_t length, pg_token* slice) {
    if (!empty_output(slice)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::derive_data, owner, offset, length, false, *slice);
}

extern "C" pg_status PG_CALL pg_data_retain(pg_token owner, pg_token* retained) {
    if (!empty_output(retained)) {
        return PG_INVALID_ARGUMENT;
    }

    return call_runtime(&Runtime::derive_data, owner, uint64_t{0}, uint64_t{0}, true, *retained);
}

extern "C" pg_status PG_CALL pg_data_release(pg_token owner) {
    return call_runtime(&Runtime::release_data, owner);
}

extern "C" pg_status PG_CALL pg_data_size(pg_token owner, uint64_t* size) {
    if (!aligned(size)) {
        return PG_INVALID_ARGUMENT;
    }

    polyglue::DataTicket ticket;
    const auto status = call_runtime(&Runtime::find_data, owner, ticket);
    *size = status == PG_OK ? ticket.length : 0;
    return status;
}

extern "C" pg_status PG_CALL pg_data_read(pg_token owner, pg_data_reader reader, void* cookie) {
    if (reader == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    polyglue::DataTicket ticket;
    const auto status = call_runtime(&Runtime::begin_data_access, owner, false, ticket);

    if (status != PG_OK) {
        return status;
    }

    // The lease keeps the storage and range alive while the reader runs outside every runtime lock.
    const auto read = reader(cookie, pg_bytes_view{ticket.storage->data() + ticket.offset, ticket.length});
    Runtime::instance().end_data_access(ticket, false);
    return read;
}

extern "C" pg_status PG_CALL pg_data_write(pg_token owner, pg_data_writer writer, void* cookie) {
    if (writer == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    polyglue::DataTicket ticket;
    const auto status = call_runtime(&Runtime::begin_data_access, owner, true, ticket);

    if (status != PG_OK) {
        return status;
    }

    const auto written = writer(cookie, pg_mutable_bytes_view{ticket.storage->data() + ticket.offset, ticket.length});
    Runtime::instance().end_data_access(ticket, true);
    return written;
}

extern "C" void PG_CALL pg_data_copy_count(uint64_t* copies, uint64_t* bytes) {
    if (copies != nullptr) {
        *copies = data_copies.load(std::memory_order_relaxed);
    }

    if (bytes != nullptr) {
        *bytes = data_copied_bytes.load(std::memory_order_relaxed);
    }
}
