#include <polyglue/abi.h>

#include "abi-helpers.hpp"

using polyglue::Runtime;
using polyglue::TicketKind;
using polyglue::abi::aligned;
using polyglue::abi::call_runtime;
using polyglue::abi::overlaps;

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

extern "C" pg_status PG_CALL pg_context_attach(pg_token scope, pg_token* attachment) {
    if (!aligned(attachment)) {
        return PG_INVALID_ARGUMENT;
    }

    *attachment = {};
    return call_runtime(&Runtime::attach, scope, *attachment);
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
