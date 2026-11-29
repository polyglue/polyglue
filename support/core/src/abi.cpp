#include <polyglue/abi.h>

#include <cstddef>
#include <cstdint>
#include <new>

#include "runtime.hpp"
#include "ticket-kind.hpp"

namespace {

template <typename T>
bool aligned(const T* pointer) noexcept {
    return pointer != nullptr && reinterpret_cast<std::uintptr_t>(pointer) % alignof(T) == 0;
}

bool overlaps(const void* left, std::size_t left_size, const void* right, std::size_t right_size) noexcept {
    const auto left_address = reinterpret_cast<std::uintptr_t>(left);
    const auto right_address = reinterpret_cast<std::uintptr_t>(right);

    if (left_address <= right_address) {
        return right_address - left_address < left_size;
    }

    return left_address - right_address < right_size;
}

template <typename Action, typename... Args>
pg_status call_runtime(Action action, Args&&... args) noexcept {
    try {
        return (polyglue::Runtime::instance().*action)(static_cast<Args&&>(args)...);
    } catch (const std::bad_alloc&) {
        return PG_RESOURCE_EXHAUSTED;
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}

}  // namespace

extern "C" pg_status PG_CALL pg_context_open(pg_token* control) {
    if (!aligned(control)) {
        return PG_INVALID_ARGUMENT;
    }

    *control = {};
    return call_runtime(&polyglue::Runtime::open, *control);
}

extern "C" pg_status PG_CALL pg_context_close(pg_token control) {
    return call_runtime(&polyglue::Runtime::close, control);
}

extern "C" pg_status PG_CALL pg_context_release(pg_token control) {
    return call_runtime(&polyglue::Runtime::release_context, control);
}

extern "C" pg_status PG_CALL pg_provider_create(pg_token control, const pg_provider_descriptor* descriptor, pg_token* owner) {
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

    return call_runtime(&polyglue::Runtime::create, control, *descriptor, *owner);
}

extern "C" pg_status PG_CALL pg_provider_retain(pg_token owner, pg_token* retained) {
    if (!aligned(retained)) {
        return PG_INVALID_ARGUMENT;
    }

    *retained = {};
    return call_runtime(&polyglue::Runtime::retain, owner, *retained);
}

extern "C" pg_status PG_CALL pg_provider_release(pg_token owner) {
    return call_runtime(&polyglue::Runtime::retire, owner, polyglue::TicketKind::provider);
}

extern "C" pg_status PG_CALL pg_provider_enter(pg_token owner, pg_contract_id contract, uint32_t table_size, pg_provider_call* call) {
    if (!aligned(call)) {
        return PG_INVALID_ARGUMENT;
    }

    *call = {};
    return call_runtime(&polyglue::Runtime::enter, owner, contract, table_size, *call);
}

extern "C" pg_status PG_CALL pg_provider_leave(pg_token pin) {
    return call_runtime(&polyglue::Runtime::retire, pin, polyglue::TicketKind::invocation);
}
