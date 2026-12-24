#include <polyglue/abi.h>
#include <polyglue/async.h>
#include <polyglue/cancellation.h>
#include <polyglue/data.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/dart-attachment.hpp>
#include <polyglue/dart-creators.hpp>
#include <polyglue/dart-entry.hpp>
#include <polyglue/dart-job.hpp>
#include <polyglue/dart-releaser.hpp>
#include <polyglue/dart-stream-producer.hpp>
#include <polyglue/data-lease.hpp>
#include <system_error>
#include <thread>

namespace dart = polyglue::dart;

namespace polyglue::dart {

// The releases of the references Dart finalizers drop, which the releaser thread runs. Each frees the token storage Dart allocated.
class Finalized {
   public:
    static void owner(void* token) noexcept {
        (void)polyglue_provider_release(*static_cast<abi::Token*>(token), nullptr);
        std::free(token);
    }

    static void stream(void* token) noexcept {
        (void)polyglue_stream_release(*static_cast<abi::Token*>(token), nullptr);
        std::free(token);
    }

    static void cancelSource(void* source) noexcept {
        (void)polyglue_cancel_source_release(*static_cast<abi::Token*>(source), nullptr);
        std::free(source);
    }

    static void cancelToken(void* token) noexcept {
        (void)polyglue_cancel_token_release(*static_cast<abi::Token*>(token), nullptr);
        std::free(token);
    }

    static void data(void* owner) noexcept {
        (void)polyglue_data_release(*static_cast<abi::Token*>(owner), nullptr);
        std::free(owner);
    }

    static void weak(void* ticket) noexcept {
        (void)polyglue_weak_release(*static_cast<abi::Token*>(ticket), nullptr);
        std::free(ticket);
    }
};

}  // namespace polyglue::dart

extern "C" POLYGLUE_DART_EXPORT std::uint32_t POLYGLUE_CALL polyglue_dart_abi() {
    return 12;
}

// Each isolate attaches to the process runtime, so closing the attachment clears the services it set. The api is the function table of the Dart VM that runs the isolate.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_attach(const void* api, dart::Invoke invoke, dart::Notify notify, dart::Attachment** output) {
    if (invoke == nullptr || notify == nullptr || output == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    dart::Vm vm;

    if (!dart::Vm::resolve(api, vm)) {
        return polyglue::Status::IncompatibleAbi;
    }

    if (vm.currentIsolate() == nullptr) {
        return polyglue::Status::WrongExecutor;
    }

    std::unique_ptr<dart::Attachment> attachment(new (std::nothrow) dart::Attachment(vm, invoke, notify));

    if (!attachment) {
        return polyglue::Status::ResourceExhausted;
    }

    const polyglue::abi::Executor executor{{polyglue::abi::abiVersion, sizeof(polyglue::abi::Executor)}, attachment.get(), dart::Attachment::isCurrent, dart::Attachment::submit, dart::Attachment::release};
    polyglue::abi::Token context{};
    const auto opened = polyglue_runtime_context(&context, nullptr);

    if (opened != polyglue::Status::Ok) {
        return opened;
    }

    polyglue::abi::Token scope{};
    const auto attached = polyglue_context_attach(context, &executor, polyglue::abi::entryAnyThread, &scope, nullptr);

    if (attached != polyglue::Status::Ok) {
        return attached;
    }

    attachment->adoptScope(scope);
    *output = attachment.release();
    return polyglue::Status::Ok;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_close_services(dart::Attachment* attachment) {
    if (attachment == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    // The observers of the slots this isolate set run on this thread and may call Dart.
    const dart::Entry entry(attachment);
    const auto status = polyglue_attachment_close(attachment->scope(), nullptr);

    if (status != polyglue::Status::Ok && status != polyglue::Status::DrainPending) {
        return status;
    }

    return dart::Creators::withdraw(attachment);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_detach(dart::Attachment* attachment, std::uint64_t timeoutMilliseconds) {
    if (attachment == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const auto scope = attachment->scope();
    auto closed = polyglue_attachment_close(scope, nullptr);

    if (closed == polyglue::Status::DrainPending) {
        closed = polyglue_attachment_await_closed(scope, timeoutMilliseconds, nullptr);
    }

    if (closed != polyglue::Status::Ok) {
        return closed;
    }

    if (!attachment->awaitDrained(std::chrono::milliseconds(timeoutMilliseconds))) {
        return polyglue::Status::DrainPending;
    }

    const auto withdrawn = dart::Creators::withdraw(attachment);

    if (withdrawn != polyglue::Status::Ok) {
        return withdrawn;
    }

    const auto released = polyglue_attachment_release(scope, nullptr);

    if (released != polyglue::Status::Ok) {
        return released;
    }

    delete attachment;
    return polyglue::Status::Ok;
}

// Marks a ticket as held by the isolate, so a call through it fails once the isolate closes.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_hold(const dart::Attachment* attachment, const polyglue_token* ticket) {
    return attachment == nullptr || ticket == nullptr ? polyglue::Status::InvalidArgument : polyglue_attachment_hold(attachment->scope(), *ticket, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_service_observation_close(const polyglue_token* observation) {
    return observation == nullptr ? polyglue::Status::InvalidArgument : polyglue_service_observation_close(*observation, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT void* POLYGLUE_CALL polyglue_dart_allocate(std::size_t bytes) {
    return std::calloc(1, bytes);
}

extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_free(void* storage) {
    std::free(storage);
}

extern "C" POLYGLUE_DART_EXPORT std::size_t POLYGLUE_CALL polyglue_dart_token_size() {
    return sizeof(polyglue::abi::Token);
}

// The last release runs the destructor of the implementation on this thread, which may call Dart. A reference can outlive the attachment of its isolate, and Dart then passes none.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_provider_release(dart::Attachment* attachment, const polyglue_token* owner) {
    if (owner == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);
    return polyglue_provider_release(*owner, nullptr);
}

// A NativeFinalizer calls this when the collector drops a Dart reference that was never released. It runs during garbage collection or isolate shutdown, where releasing the owner could run destructors that reach Dart, so the releaser thread releases it and frees its token. Nothing can receive the status there.
extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_owner_finalize(void* token) {
    dart::Releaser::defer(dart::Finalized::owner, token);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_provider_retain(const polyglue_token* borrowed, polyglue_token* retained) {
    return borrowed == nullptr || retained == nullptr ? polyglue::Status::InvalidArgument : polyglue_provider_retain(*borrowed, retained, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue::detail::ByteValues* POLYGLUE_CALL polyglue_dart_values_create(std::uint32_t count) {
    return polyglue::detail::ByteValues::create(count).release();
}

extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_values_release(polyglue::detail::ByteValues* values) {
    delete values;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_values_allocate(polyglue::detail::ByteValues* values, std::uint32_t index, std::uint64_t size, polyglue_bytes_view* output) {
    return values == nullptr || output == nullptr ? polyglue::Status::InvalidArgument : values->allocate(index, size, *output);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_values_read(const polyglue::detail::ByteValues* values, std::uint32_t index, polyglue_bytes_view* output) {
    if (values == nullptr || output == nullptr || !values->has(index)) {
        return polyglue::Status::InvalidDescriptor;
    }

    *output = values->view(index);
    return polyglue::Status::Ok;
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

// Posts the key to the isolate once, when the watched async operation or stream subscription retires the notification.
class Watch {
   public:
    template <typename Arm>
    static Status arm(Attachment* attachment, const abi::Token* target, std::uint32_t key, Arm watch) {
        if (attachment == nullptr || target == nullptr || key == 0) {
            return Status::InvalidArgument;
        }

        auto* pending = new (std::nothrow) AsyncNotification{attachment, key};

        if (pending == nullptr) {
            return Status::ResourceExhausted;
        }

        attachment->addPending();
        abi::Notification notification{pending, AsyncNotification::notify, AsyncNotification::destroy};
        const auto status = static_cast<Status>(watch(*target, &notification, nullptr));

        if (status != Status::Ok) {
            delete pending;
            attachment->discardPending();
        }

        return status;
    }
};

}  // namespace polyglue::dart

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_async_watch(dart::Attachment* attachment, const polyglue_token* operation, std::uint32_t key) {
    return dart::Watch::arm(attachment, operation, key, polyglue_async_watch);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_async_release(dart::Attachment* attachment, const polyglue_token* operation) {
    if (operation == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);
    return polyglue_async_operation_release(*operation, nullptr);
}

// Subscribing consumes the source, so the source is released whether or not the subscription starts.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_stream_subscribe(dart::Attachment* attachment, const polyglue_token* source, polyglue_token* subscription) {
    if (attachment == nullptr || source == nullptr || subscription == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);
    const auto status = polyglue_stream_subscribe(*source, subscription, nullptr);
    const auto released = polyglue_stream_release(*source, nullptr);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    const auto held = released == polyglue::Status::Ok ? polyglue_attachment_hold(attachment->scope(), *subscription, nullptr) : released;

    if (held != polyglue::Status::Ok) {
        (void)polyglue_stream_cancel(*subscription, nullptr);
        (void)polyglue_stream_release(*subscription, nullptr);
    }

    return held;
}

// The request wakes the producer on this thread, which may call Dart for its next item.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_stream_request(dart::Attachment* attachment, const polyglue_token* subscription, std::uint64_t count) {
    if (attachment == nullptr || subscription == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);
    return polyglue_stream_request(*subscription, count, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_stream_watch(dart::Attachment* attachment, const polyglue_token* subscription, std::uint32_t key) {
    return dart::Watch::arm(attachment, subscription, key, polyglue_stream_watch);
}

// The cancellation tells the producer on this thread, which may call Dart while it stops.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_stream_cancel(dart::Attachment* attachment, const polyglue_token* subscription) {
    if (attachment == nullptr || subscription == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);
    return polyglue_stream_cancel(*subscription, nullptr);
}

// Releasing a stream that has not ended stops its producer on this thread, which may call Dart.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_stream_release(dart::Attachment* attachment, const polyglue_token* ticket) {
    if (ticket == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);
    return polyglue_stream_release(*ticket, nullptr);
}

// Creates a stream that a Dart implementation produces. The attachment keeps the producer until Dart ends it, and the source goes to native code in the result words. The key is posted once when the reader leaves.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_stream_create(dart::Attachment* attachment, std::uint32_t key, dart::StreamProducer** producer, polyglue_token* source) {
    return dart::StreamProducer::create(attachment, key, producer, source);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_stream_producer_watch(const dart::StreamProducer* producer, std::uint32_t key) {
    return producer == nullptr || key == 0 ? polyglue::Status::InvalidArgument : producer->watchDemand(key);
}

// Ends a stream and forgets its producer. The end resumes a reader on this thread, which may call Dart again. A failed Dart producer passes the details it reported, which this call takes, and without details the stream ends with the status alone.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_stream_finish(dart::Attachment* attachment, dart::StreamProducer* producer, polyglue_status status, polyglue_error_details* details) {
    if (attachment == nullptr || producer == nullptr) {
        polyglue_error_details_destroy(details);
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);
    return dart::StreamProducer::finish(producer, static_cast<polyglue::Status>(status), details);
}

// A NativeFinalizer calls this when the collector drops a stream that Dart never listened to, so its producer stops. The releaser thread releases the source and frees its token.
extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_stream_finalize(void* token) {
    dart::Releaser::defer(dart::Finalized::stream, token);
}

// A cancellation source belongs to the process runtime, so Dart creates one without a context of its own.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_cancel_source_create(polyglue_token* source) {
    if (source == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::abi::Token context{};
    const auto status = polyglue_runtime_context(&context, nullptr);
    return status != polyglue::Status::Ok ? status : polyglue_cancel_source_create(context, source, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_cancel_source_token(const polyglue_token* source, polyglue_token* token) {
    return source == nullptr || token == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_source_token(*source, token, nullptr);
}

// The request notifies the observers on this thread, which may call Dart before it returns.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_cancel_source_request(dart::Attachment* attachment, const polyglue_token* source) {
    if (attachment == nullptr || source == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);
    return polyglue_cancel_source_request(*source, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_cancel_source_release(const polyglue_token* source) {
    return source == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_source_release(*source, nullptr);
}

// A NativeFinalizer calls this when the collector drops a source Dart never released. Releasing a source never cancels it.
extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_cancel_source_finalize(void* source) {
    dart::Releaser::defer(dart::Finalized::cancelSource, source);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_cancel_token_requested(const polyglue_token* token, std::uint8_t* requested) {
    return token == nullptr || requested == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_token_requested(*token, requested, nullptr);
}

// Retains a token native code lends to a Dart implementation for one call, so Dart observes it after the call returns.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_cancel_token_retain(const polyglue_token* lent, polyglue_token* retained) {
    return lent == nullptr || retained == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_token_retain(*lent, retained, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_cancel_token_release(const polyglue_token* token) {
    return token == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_token_release(*token, nullptr);
}

// A NativeFinalizer calls this when the collector drops a token Dart never released.
extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_cancel_token_finalize(void* token) {
    dart::Releaser::defer(dart::Finalized::cancelToken, token);
}

// Shared buffers belong to the process runtime, so Dart allocates and copies them without a context of its own.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_data_allocate(std::uint64_t size, polyglue_token* owner) {
    if (owner == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::abi::Token context{};
    const auto status = polyglue_runtime_context(&context, nullptr);
    return status != polyglue::Status::Ok ? status : polyglue_data_allocate(context, size, owner, nullptr);
}

// Copies bytes Dart lends for this call into new shared storage, so the Dart heap never backs a buffer.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_data_copy(const std::uint8_t* bytes, std::uint64_t size, polyglue_token* owner) {
    if (owner == nullptr || (bytes == nullptr && size != 0)) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::abi::Token context{};
    const auto status = polyglue_runtime_context(&context, nullptr);
    return status != polyglue::Status::Ok ? status : polyglue_data_copy(context, polyglue::abi::BytesView{bytes, size}, owner, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_data_size(const polyglue_token* owner, std::uint64_t* size) {
    return owner == nullptr || size == nullptr ? polyglue::Status::InvalidArgument : polyglue_data_size(*owner, size, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_data_slice(const polyglue_token* owner, std::uint64_t offset, std::uint64_t length, polyglue_token* slice) {
    return owner == nullptr || slice == nullptr ? polyglue::Status::InvalidArgument : polyglue_data_slice(*owner, offset, length, slice, nullptr);
}

// Copies the bytes into storage Dart allocated with the size it read first, under a scoped read lease. A size that changed in between fails instead of truncating.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_data_read(const polyglue_token* owner, std::uint8_t* target, std::uint64_t capacity) {
    if (owner == nullptr || (target == nullptr && capacity != 0)) {
        return polyglue::Status::InvalidArgument;
    }

    // clang-format off
    return polyglue::detail::DataLease::read(*owner, [target, capacity](polyglue::abi::BytesView view) noexcept -> polyglue::Status {
        if (view.size != capacity) {
            return polyglue::Status::InvalidArgument;
        }

        if (capacity != 0) {
            std::memcpy(target, view.data, static_cast<std::size_t>(capacity));
        }

        return polyglue::Status::Ok;
    });
    // clang-format on
}

// Copies bytes Dart lends for this call into the shared bytes at an offset under a write lease. Bytes past the end fail instead of being cut.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_data_write(const polyglue_token* owner, std::uint64_t offset, const std::uint8_t* source, std::uint64_t length) {
    if (owner == nullptr || (source == nullptr && length != 0)) {
        return polyglue::Status::InvalidArgument;
    }

    // clang-format off
    return polyglue::detail::DataLease::write(*owner, [offset, source, length](polyglue::abi::MutableBytesView view) noexcept -> polyglue::Status {
        if (offset > view.size || length > view.size - offset) {
            return polyglue::Status::InvalidArgument;
        }

        if (length != 0) {
            std::memcpy(view.data + offset, source, static_cast<std::size_t>(length));
        }

        return polyglue::Status::Ok;
    });
    // clang-format on
}

// A new reference to the same storage, so a Dart implementation keeps a DataRef its caller lent, or hands one to its caller.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_data_retain(const polyglue_token* owner, polyglue_token* retained) {
    return owner == nullptr || retained == nullptr ? polyglue::Status::InvalidArgument : polyglue_data_retain(*owner, retained, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_data_copy_count(std::uint64_t* copies, std::uint64_t* bytes) {
    polyglue_data_copy_count(copies, bytes);
}

// The last release runs the deleter the app gave the buffer on this thread, which may call Dart.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_data_release(dart::Attachment* attachment, const polyglue_token* owner) {
    if (owner == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);
    return polyglue_data_release(*owner, nullptr);
}

// A NativeFinalizer calls this when the collector drops a buffer reference Dart never released.
extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_data_finalize(void* owner) {
    dart::Releaser::defer(dart::Finalized::data, owner);
}

// A weak ticket names an implementation without keeping it alive. Weakening takes the owner of a reference that crosses as a provider.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_weak_weaken(const polyglue_token* owner, polyglue_token* weak) {
    return owner == nullptr || weak == nullptr ? polyglue::Status::InvalidArgument : polyglue_provider_weaken(*owner, weak, nullptr);
}

// Takes a new owner while the implementation lives, and reports absence after its last owner has gone.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_weak_upgrade(const polyglue_token* weak, polyglue_token* owner, std::uint32_t* present) {
    return weak == nullptr || owner == nullptr || present == nullptr ? polyglue::Status::InvalidArgument : polyglue_weak_upgrade(*weak, owner, present, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_weak_retain(const polyglue_token* weak, polyglue_token* retained) {
    return weak == nullptr || retained == nullptr ? polyglue::Status::InvalidArgument : polyglue_weak_retain(*weak, retained, nullptr);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_weak_release(const polyglue_token* weak) {
    return weak == nullptr ? polyglue::Status::InvalidArgument : polyglue_weak_release(*weak, nullptr);
}

// A NativeFinalizer calls this when the collector drops a weak reference Dart never released.
extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_weak_finalize(void* ticket) {
    dart::Releaser::defer(dart::Finalized::weak, ticket);
}

namespace polyglue::dart {

// What the isolate reads to run one queued async operation on its Dart implementation.
struct JobView {
    Job* job;
    std::uint32_t key;
    std::uint32_t operation;
    const std::uint64_t* input;
    const detail::ByteValues* inputValues;
    std::uint64_t* output;
    detail::ByteValues* outputValues;
    abi::ErrorDetails** details;
    std::uint32_t waiting;
};

class Jobs {
   public:
    // Completes the operation with the result the Dart implementation wrote, or fails it, then ends the implementation's execution. A waiting job belongs to its caller, which resumes once it is signalled.
    static void finish(Job* job, Status status) noexcept {
        auto* attachment = job->attachment();
        attachment->retire(job);

        if (auto* waiter = job->waiter()) {
            attachment->discardPending();
            waiter->signal(status);
            return;
        }

        const auto execution = job->execution();
        const auto completion = job->completion();
        (void)job->finish(status);
        (void)polyglue_async_execution_end(execution, nullptr);
        (void)polyglue_async_execution_release(execution, nullptr);
        (void)polyglue_async_completion_release(completion, nullptr);
        delete job;
        attachment->discardPending();
    }

    static bool cancelled(const Job* job) noexcept {
        std::uint8_t cancelled = 0;
        const auto status = polyglue_async_execution_cancelled(job->execution(), &cancelled, nullptr);
        return status != Status::Ok || cancelled != 0;
    }
};

// Releases what an isolate group left open when it ended without closing PolyGlue.
class IsolateEnd {
   public:
    static void cleanUp(Attachment* attachment) noexcept {
        while (auto* job = attachment->unfinished()) {
            abandon(job);
        }

        while (auto* job = attachment->takeJob()) {
            abandon(job);
        }

        while (const auto producer = attachment->openStream()) {
            abi::ErrorDetails* details = nullptr;
            Failure::explain(&details, Status::ClosedContext, Failure::isolateEnded);
            (void)StreamProducer::finish(producer.get(), Status::ClosedContext, details);
        }

        (void)polyglue_dart_close_services(attachment);
        (void)polyglue_dart_detach(attachment, 0);
    }

   private:
    // The caller learns why its call never finished. An implementation that already reported its own failure keeps it.
    static void abandon(Job* job) noexcept {
        Failure::explain(job->details(), Status::ClosedContext, Failure::isolateEnded);
        Jobs::finish(job, Status::ClosedContext);
    }
};

}  // namespace polyglue::dart

// Takes the next queued call for this isolate. An async operation its caller already cancelled fails here, before Dart starts the work. A completed operation resumes its caller on this thread, which may call Dart again.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_job_next(dart::Attachment* attachment, dart::JobView* view) {
    if (attachment == nullptr || view == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    const dart::Entry entry(attachment);

    while (auto* job = attachment->takeJob()) {
        const auto waiting = job->waiter() != nullptr;

        if (!waiting && dart::Jobs::cancelled(job)) {
            dart::Jobs::finish(job, polyglue::Status::Cancelled);
            continue;
        }

        *view = dart::JobView{job, job->key(), job->operation(), job->inputView(), job->inputValuesView(), job->output(), job->outputValues(), job->details(), waiting ? 1U : 0U};
        return polyglue::Status::Ok;
    }

    return polyglue::Status::NotReady;
}

extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_job_finish(dart::Job* job, polyglue_status status) {
    if (job != nullptr) {
        const dart::Entry entry(job->attachment());
        dart::Jobs::finish(job, static_cast<polyglue::Status>(status));
    }
}

// Runs when the isolate group of an attachment ends while the attachment is still open, as in a Flutter hot restart. The isolate can no longer run Dart code or receive posts, so its queued and running operations and its streams fail, its implementations leave their slots and its observations close. Those steps notify other isolates, and the VM forbids any listener call during a finalizer, so one cleanup thread runs them after the finalizer returns. A finalizer has no caller to report to: when the thread cannot start, the attachment stays open and its slots keep their implementations, and an attachment with work still pending stays allocated, because that work may still reach it.
extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_isolate_end(void* attachment) {
    auto* ended = static_cast<dart::Attachment*>(attachment);
    ended->end();

    try {
        std::thread(dart::IsolateEnd::cleanUp, ended).detach();
    } catch (const std::system_error&) {
        return;
    }
}

// Reads the operation (0), phase (1) or message (2) of the details a failed call published.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_error_details_read(const polyglue_error_details* details, std::uint32_t part, polyglue_bytes_view* view) {
    if (details == nullptr || view == nullptr || part > 2) {
        return polyglue::Status::InvalidArgument;
    }

    *view = part == 0 ? polyglue_error_details_operation(details) : part == 1 ? polyglue_error_details_phase(details)
                                                                              : polyglue_error_details_message(details);
    return polyglue::Status::Ok;
}

extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_error_details_destroy(polyglue_error_details* details) {
    polyglue_error_details_destroy(details);
}

// Publishes what a Dart implementation reported for its failure into the native caller's details.
extern "C" POLYGLUE_DART_EXPORT void POLYGLUE_CALL polyglue_dart_error_details_report(polyglue_error_details** details, polyglue_status status, const std::uint8_t* operation, std::uint64_t operationSize, const std::uint8_t* phase, std::uint64_t phaseSize, const std::uint8_t* message, std::uint64_t messageSize) {
    polyglue_error_details_publish(details, status, polyglue::abi::BytesView{operation, operationSize}, polyglue::abi::BytesView{phase, phaseSize}, polyglue::abi::BytesView{message, messageSize});
}
