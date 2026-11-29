#include <cstddef>
#include <cstdlib>
#include <new>
#include <polyglue/dart-attachment.hpp>

namespace dart = polyglue::dart;

extern "C" PG_DART_EXPORT std::uint32_t PG_CALL pg_dart_abi() {
    return PG_ABI_VERSION;
}

extern "C" PG_DART_EXPORT dart::Attachment* PG_CALL pg_dart_attach(dart::Invoke invoke, dart::Notify notify) {
    return invoke == nullptr || notify == nullptr ? nullptr : new (std::nothrow) dart::Attachment(invoke, notify);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_dart_detach(dart::Attachment* attachment) {
    if (attachment == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    if (!attachment->drained()) {
        return PG_DRAIN_PENDING;
    }

    delete attachment;
    return PG_OK;
}

extern "C" PG_DART_EXPORT void* PG_CALL pg_dart_allocate(std::size_t bytes) {
    return std::calloc(1, bytes);
}

extern "C" PG_DART_EXPORT void PG_CALL pg_dart_free(void* storage) {
    std::free(storage);
}

extern "C" PG_DART_EXPORT std::size_t PG_CALL pg_dart_token_size() {
    return sizeof(pg_token);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_dart_context_open(pg_token* output) {
    return pg_context_open(output);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_dart_context_close(const pg_token* control) {
    if (control == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    const auto status = pg_context_close(*control);
    return status == PG_OK ? pg_context_release(*control) : status;
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_dart_provider_release(const pg_token* owner) {
    return owner == nullptr ? PG_INVALID_ARGUMENT : pg_provider_release(*owner);
}
