#include <polyglue/async.h>
#include <polyglue/service.h>

#include <cstddef>
#include <cstdlib>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/dart-attachment.hpp>

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT std::uint32_t POLYGLUE_CALL polyglue_dart_abi() {
    return 4;
}

// Each isolate attaches to the process runtime, so closing the attachment clears the services it set.
extern "C" POLYGLUE_DART_EXPORT dart::Attachment* POLYGLUE_CALL polyglue_dart_attach(dart::Invoke invoke, dart::Notify notify) {
    if (invoke == nullptr || notify == nullptr) {
        return nullptr;
    }

    auto* attachment = new (std::nothrow) dart::Attachment(invoke, notify);

    if (attachment == nullptr) {
        return nullptr;
    }

    const polyglue_executor executor{{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, attachment, dart::Attachment::isCurrent, dart::Attachment::submit, dart::Attachment::release};
    polyglue_token context{};
    polyglue_token scope{};

    if (polyglue_runtime_context(&context) != POLYGLUE_OK || polyglue_context_attach(context, &executor, &scope) != POLYGLUE_OK) {
        delete attachment;
        return nullptr;
    }

    attachment->adoptScope(scope);
    return attachment;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_close_services(dart::Attachment* attachment) {
    if (attachment == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto status = polyglue_attachment_close(attachment->scope());
    return status == POLYGLUE_DRAIN_PENDING ? POLYGLUE_OK : status;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_detach(dart::Attachment* attachment) {
    if (attachment == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!attachment->drained()) {
        return POLYGLUE_DRAIN_PENDING;
    }

    const auto scope = attachment->scope();
    const auto closed = polyglue_attachment_close(scope);

    if (closed != POLYGLUE_OK) {
        return closed;
    }

    const auto released = polyglue_attachment_release(scope);

    if (released != POLYGLUE_OK) {
        return released;
    }

    delete attachment;
    return POLYGLUE_OK;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_service_observation_close(const polyglue_token* observation) {
    return observation == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_service_observation_close(*observation);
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

namespace polyglue::dart {

struct AsyncNotification {
    Attachment* attachment;
    std::uint32_t key;

    static void POLYGLUE_CALL notify(void*) noexcept {}

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        // Post readiness as the native notification retires.
        const auto* notification = static_cast<AsyncNotification*>(data);
        auto* attachment = notification->attachment;
        const auto key = notification->key;
        delete notification;
        attachment->notifyAndRemovePending(key);
    }
};

}  // namespace polyglue::dart

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_async_watch(dart::Attachment* attachment, const polyglue_token* operation, std::uint32_t key) {
    if (attachment == nullptr || operation == nullptr || key == 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!attachment->onOwnerThread()) {
        return POLYGLUE_INVALID_STATE;
    }

    auto* watch = new (std::nothrow) dart::AsyncNotification{attachment, key};

    if (watch == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    attachment->addPending();
    polyglue_notification notification{watch, dart::AsyncNotification::notify, dart::AsyncNotification::destroy};
    const auto status = polyglue_async_watch(*operation, &notification);

    if (status != POLYGLUE_OK) {
        delete watch;
        attachment->discardPending();
    }

    return status;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_async_release(const polyglue_token* operation) {
    return operation == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_async_operation_release(*operation);
}
