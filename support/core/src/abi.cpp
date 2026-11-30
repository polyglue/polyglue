#include <polyglue/abi.h>
#include <polyglue/executor.h>

#include <new>
#include <string>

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

extern "C" pg_status PG_CALL pg_provider_leave(pg_token pin) {
    return call_runtime(&Runtime::retire, pin, TicketKind::invocation);
}
