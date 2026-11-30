#include <cstddef>
#include <cstdlib>
#include <new>
#include <polyglue/dart-attachment.hpp>
#include <polyglue/async.h>
#include <polyglue/byte-values.hpp>

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT std::uint32_t POLYGLUE_CALL polyglue_dart_abi() {
    return 3;
}

extern "C" POLYGLUE_DART_EXPORT dart::Attachment* POLYGLUE_CALL polyglue_dart_attach(dart::Invoke invoke, dart::Notify notify) {
    return invoke == nullptr || notify == nullptr ? nullptr : new (std::nothrow) dart::Attachment(invoke, notify);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_detach(dart::Attachment* attachment) {
    if (attachment == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!attachment->drained()) {
        return POLYGLUE_DRAIN_PENDING;
    }

    delete attachment;
    return POLYGLUE_OK;
}

extern "C" POLYGLUE_DART_EXPORT void* POLYGLUE_CALL polyglue_dart_allocate(std::size_t bytes) {
    return std::calloc(1, bytes);
}

extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_free(void* storage) {
    std::free(storage);
}

extern "C" POLYGLUE_DART_EXPORT std::size_t POLYGLUE_CALL polyglue_dart_token_size() {
    return sizeof(polyglue_token);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_context_open(polyglue_token* output) {
    return polyglue_context_open(output);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_context_close(const polyglue_token* control) {
    if (control == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto status = polyglue_context_close(*control);
    return status == POLYGLUE_OK ? polyglue_context_release(*control) : status;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_provider_release(const polyglue_token* owner) {
    return owner == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_provider_release(*owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue::ByteValues* POLYGLUE_CALL polyglue_dart_values_create(std::uint32_t count) {
    return polyglue::ByteValues::create(count).release();
}

extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_values_release(polyglue::ByteValues* values) {
    delete values;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_values_allocate(polyglue::ByteValues* values, std::uint32_t index, std::uint64_t size, polyglue_bytes_view* output) {
    return values == nullptr || output == nullptr ? POLYGLUE_INVALID_ARGUMENT : values->allocate(index, size, *output);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_values_read(const polyglue::ByteValues* values, std::uint32_t index, polyglue_bytes_view* output) {
    if (values == nullptr || output == nullptr || !values->has(index)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    *output = values->view(index);
    return POLYGLUE_OK;
}

namespace {

struct AsyncNotification {
    dart::Attachment* attachment;
    std::uint32_t key;

    static void POLYGLUE_CALL notify(void*) noexcept {}

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        // Post readiness as the native notification retires.
        const auto* notification = static_cast<AsyncNotification*>(data);
        auto* attachment = notification->attachment;
        const auto key = notification->key;
        delete notification;
        attachment->notify_and_remove_pending(key);
    }
};

}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_async_watch(dart::Attachment* attachment, const polyglue_token* operation, std::uint32_t key) {
    if (attachment == nullptr || operation == nullptr || key == 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!attachment->on_owner_thread()) {
        return POLYGLUE_INVALID_STATE;
    }

    auto* watch = new (std::nothrow) AsyncNotification{attachment, key};

    if (watch == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    attachment->add_pending();
    polyglue_notification notification{watch, AsyncNotification::notify, AsyncNotification::destroy};
    const auto status = polyglue_async_watch(*operation, &notification);

    if (status != POLYGLUE_OK) {
        delete watch;
        attachment->discard_pending();
    }

    return status;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_async_release(const polyglue_token* operation) {
    return operation == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_async_operation_release(*operation);
}
