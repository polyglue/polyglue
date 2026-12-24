#include <polyglue/abi.h>
#include <polyglue/async.h>
#include <polyglue/cancellation.h>
#include <polyglue/data.h>
#include <polyglue/error-details.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/csharp-attachment.hpp>
#include <polyglue/csharp-cancel-watch.hpp>
#include <polyglue/csharp-host.hpp>
#include <polyglue/data-lease.hpp>

namespace polyglue::csharp {

// Tells .NET that an async operation it started has settled or that a stream it reads has an event. The notification retires once, when it fires or when its operation or subscription goes away.
class ReadyWatch {
   public:
    explicit ReadyWatch(std::intptr_t key) noexcept : storedKey(key) {}

    static void POLYGLUE_CALL notify(void*) noexcept {}

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        auto* watch = static_cast<ReadyWatch*>(data);
        const auto key = watch->storedKey;
        delete watch;
        Host::ready(key);
    }

   private:
    std::intptr_t storedKey;
};

}  // namespace polyglue::csharp

namespace csharp = polyglue::csharp;

extern "C" POLYGLUE_CSHARP_EXPORT std::uint32_t POLYGLUE_CALL polyglue_csharp_abi() {
    return 12;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_attach(csharp::Dispatch dispatch, csharp::Start start, csharp::Release release, csharp::Ready ready, csharp::Signal signal, csharp::Create create) {
    return csharp::Host::attach(dispatch, start, release, ready, signal, create);
}

// Closes the attachment of .NET and waits up to the time limit until native code released every C# object it holds.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_detach(std::uint64_t timeoutMilliseconds) {
    return csharp::Attachment::close(timeoutMilliseconds);
}

// Marks a ticket as held by .NET, so a call through it fails once .NET closes.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_hold(const polyglue_token* ticket) {
    return ticket == nullptr ? polyglue::Status::InvalidArgument : csharp::Attachment::hold(*ticket);
}

// Ends an async operation C# started, once its task finished. The words C# wrote into the job's output are its result.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_job_finish(csharp::Job* job, polyglue_status status) {
    return job == nullptr ? polyglue::Status::InvalidArgument : csharp::Job::end(job, static_cast<polyglue::Status>(status));
}

// Tells a .NET token source when the caller of an async operation C# runs cancels it. Ending the job retires the watch, and .NET frees the source's handle then.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_job_watch(const csharp::Job* job, std::intptr_t key) {
    if (job == nullptr || key == 0) {
        return polyglue::Status::InvalidArgument;
    }

    auto* watch = new (std::nothrow) csharp::CancelWatch(key);

    if (watch == nullptr) {
        return polyglue::Status::ResourceExhausted;
    }

    polyglue::abi::Notification notification{watch, csharp::CancelWatch::notify, csharp::CancelWatch::destroy};
    const auto status = polyglue_async_execution_watch(job->execution(), &notification, nullptr);

    if (status != polyglue::Status::Ok) {
        delete watch;
    }

    return status;
}

extern "C" POLYGLUE_CSHARP_EXPORT void* POLYGLUE_CALL polyglue_csharp_allocate(std::size_t bytes) {
    return std::calloc(1, bytes);
}

extern "C" POLYGLUE_CSHARP_EXPORT void POLYGLUE_CALL polyglue_csharp_free(void* storage) {
    std::free(storage);
}

extern "C" POLYGLUE_CSHARP_EXPORT std::size_t POLYGLUE_CALL polyglue_csharp_token_size() {
    return sizeof(polyglue::abi::Token);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_provider_release(const polyglue_token* owner) {
    return owner == nullptr ? polyglue::Status::InvalidArgument : polyglue_provider_release(*owner, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_provider_retain(const polyglue_token* borrowed, polyglue_token* retained) {
    return borrowed == nullptr || retained == nullptr ? polyglue::Status::InvalidArgument : polyglue_provider_retain(*borrowed, retained, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue::detail::ByteValues* POLYGLUE_CALL polyglue_csharp_values_create(std::uint32_t count) {
    return polyglue::detail::ByteValues::create(count).release();
}

extern "C" POLYGLUE_CSHARP_EXPORT void POLYGLUE_CALL polyglue_csharp_values_release(polyglue::detail::ByteValues* values) {
    delete values;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_values_allocate(polyglue::detail::ByteValues* values, std::uint32_t index, std::uint64_t size, polyglue_bytes_view* output) {
    return values == nullptr || output == nullptr ? polyglue::Status::InvalidArgument : values->allocate(index, size, *output);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_values_read(const polyglue::detail::ByteValues* values, std::uint32_t index, polyglue_bytes_view* output) {
    if (values == nullptr || output == nullptr || !values->has(index)) {
        return polyglue::Status::InvalidDescriptor;
    }

    *output = values->view(index);
    return polyglue::Status::Ok;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_async_watch(const polyglue_token* operation, std::intptr_t key) {
    if (operation == nullptr || key == 0) {
        return polyglue::Status::InvalidArgument;
    }

    auto* watch = new (std::nothrow) csharp::ReadyWatch(key);

    if (watch == nullptr) {
        return polyglue::Status::ResourceExhausted;
    }

    polyglue::abi::Notification notification{watch, csharp::ReadyWatch::notify, csharp::ReadyWatch::destroy};
    const auto status = polyglue_async_watch(*operation, &notification, nullptr);

    if (status != polyglue::Status::Ok) {
        delete watch;
    }

    return status;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_async_cancel(const polyglue_token* operation) {
    return operation == nullptr ? polyglue::Status::InvalidArgument : polyglue_async_cancel(*operation, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_async_release(const polyglue_token* operation) {
    return operation == nullptr ? polyglue::Status::InvalidArgument : polyglue_async_operation_release(*operation, nullptr);
}

// A .NET token that a call lends to native code is linked to a source of the process runtime.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_source_create(polyglue_token* source) {
    if (source == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::abi::Token context{};
    const auto status = polyglue_runtime_context(&context, nullptr);
    return status == polyglue::Status::Ok ? polyglue_cancel_source_create(context, source, nullptr) : status;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_source_token(const polyglue_token* source, polyglue_token* token) {
    return source == nullptr || token == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_source_token(*source, token, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_source_request(const polyglue_token* source) {
    return source == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_source_request(*source, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_source_release(const polyglue_token* source) {
    return source == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_source_release(*source, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_token_requested(const polyglue_token* token, std::uint8_t* requested) {
    return token == nullptr || requested == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_token_requested(*token, requested, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_token_release(const polyglue_token* token) {
    return token == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_token_release(*token, nullptr);
}

// A C# implementation observes the token native code lent it, and .NET runs the observer when the token is cancelled.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_token_subscribe(const polyglue_token* token, std::intptr_t key, polyglue_token* observer) {
    if (token == nullptr || key == 0 || observer == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    auto* watch = new (std::nothrow) csharp::CancelWatch(key);

    if (watch == nullptr) {
        return polyglue::Status::ResourceExhausted;
    }

    polyglue::abi::Notification notification{watch, csharp::CancelWatch::notify, csharp::CancelWatch::destroy};
    const auto status = polyglue_cancel_token_subscribe(*token, &notification, observer, nullptr);

    if (status != polyglue::Status::Ok) {
        delete watch;
    }

    return status;
}

// Stops a service observation. A signal already running finishes, and .NET frees the observation's handle after it.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_service_observation_close(const polyglue_token* observation) {
    return observation == nullptr ? polyglue::Status::InvalidArgument : polyglue_service_observation_close(*observation, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_observer_release(const polyglue_token* observer) {
    return observer == nullptr ? polyglue::Status::InvalidArgument : polyglue_cancel_observer_release(*observer, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_error_message(const polyglue_error_details* details, polyglue_bytes_view* message) {
    if (details == nullptr || message == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    *message = polyglue_error_details_message(details);
    return polyglue::Status::Ok;
}

// A C# creation that fails publishes its message for the caller that found the service slot empty.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_error_create(polyglue_status status, const std::uint8_t* operation, std::size_t operationSize, const std::uint8_t* message, std::size_t messageSize, polyglue_error_details** details) {
    const polyglue::abi::BytesView phase{reinterpret_cast<const std::uint8_t*>("create"), 6};
    return polyglue_error_details_create(status, {operation, operationSize}, phase, {message, messageSize}, details);
}

extern "C" POLYGLUE_CSHARP_EXPORT void POLYGLUE_CALL polyglue_csharp_error_release(polyglue_error_details* details) {
    polyglue_error_details_destroy(details);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_data_allocate(std::uint64_t size, polyglue_token* owner) {
    if (owner == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::abi::Token context{};
    const auto status = polyglue_runtime_context(&context, nullptr);
    return status == polyglue::Status::Ok ? polyglue_data_allocate(context, size, owner, nullptr) : status;
}

// Copies bytes into new shared storage, a copy the runtime counts.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_data_copy(const std::uint8_t* data, std::uint64_t size, polyglue_token* owner) {
    if (owner == nullptr || (data == nullptr && size != 0)) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::abi::Token context{};
    const auto status = polyglue_runtime_context(&context, nullptr);
    return status == polyglue::Status::Ok ? polyglue_data_copy(context, polyglue::abi::BytesView{data, size}, owner, nullptr) : status;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_data_size(const polyglue_token* owner, std::uint64_t* size) {
    return owner == nullptr || size == nullptr ? polyglue::Status::InvalidArgument : polyglue_data_size(*owner, size, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_data_slice(const polyglue_token* owner, std::uint64_t offset, std::uint64_t length, polyglue_token* slice) {
    return owner == nullptr || slice == nullptr ? polyglue::Status::InvalidArgument : polyglue_data_slice(*owner, offset, length, slice, nullptr);
}

// Copies the shared bytes out under a read lease into a destination of exactly their size.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_data_read(const polyglue_token* owner, std::uint8_t* destination, std::uint64_t size) {
    if (owner == nullptr || (destination == nullptr && size != 0)) {
        return polyglue::Status::InvalidArgument;
    }

    // clang-format off
    return polyglue::detail::DataLease::read(*owner, [destination, size](polyglue::abi::BytesView view) noexcept -> polyglue::Status {
        if (view.size != size) {
            return polyglue::Status::InvalidArgument;
        }

        if (size != 0) {
            std::memcpy(destination, view.data, static_cast<std::size_t>(size));
        }

        return polyglue::Status::Ok;
    });
    // clang-format on
}

// Copies bytes into the shared storage at an offset under a write lease. Bytes past the end fail instead of being cut.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_data_write(const polyglue_token* owner, std::uint64_t offset, const std::uint8_t* source, std::uint64_t size) {
    if (owner == nullptr || (source == nullptr && size != 0)) {
        return polyglue::Status::InvalidArgument;
    }

    // clang-format off
    return polyglue::detail::DataLease::write(*owner, [offset, source, size](polyglue::abi::MutableBytesView view) noexcept -> polyglue::Status {
        if (offset > view.size || size > view.size - offset) {
            return polyglue::Status::InvalidArgument;
        }

        if (size != 0) {
            std::memcpy(view.data + offset, source, static_cast<std::size_t>(size));
        }

        return polyglue::Status::Ok;
    });
    // clang-format on
}

extern "C" POLYGLUE_CSHARP_EXPORT void POLYGLUE_CALL polyglue_csharp_data_copy_count(std::uint64_t* copies, std::uint64_t* bytes) {
    polyglue_data_copy_count(copies, bytes);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_data_retain(const polyglue_token* borrowed, polyglue_token* retained) {
    return borrowed == nullptr || retained == nullptr ? polyglue::Status::InvalidArgument : polyglue_data_retain(*borrowed, retained, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_data_release(const polyglue_token* owner) {
    return owner == nullptr ? polyglue::Status::InvalidArgument : polyglue_data_release(*owner, nullptr);
}

// A weak ticket names an implementation without keeping it alive. Weakening takes the owner of a reference that crosses as a provider.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_weak_weaken(const polyglue_token* owner, polyglue_token* weak) {
    return owner == nullptr || weak == nullptr ? polyglue::Status::InvalidArgument : polyglue_provider_weaken(*owner, weak, nullptr);
}

// Takes a new owner while the implementation lives, and reports absence after its last owner has gone.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_weak_upgrade(const polyglue_token* weak, polyglue_token* owner, std::uint32_t* present) {
    return weak == nullptr || owner == nullptr || present == nullptr ? polyglue::Status::InvalidArgument : polyglue_weak_upgrade(*weak, owner, present, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_weak_retain(const polyglue_token* weak, polyglue_token* retained) {
    return weak == nullptr || retained == nullptr ? polyglue::Status::InvalidArgument : polyglue_weak_retain(*weak, retained, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_weak_release(const polyglue_token* weak) {
    return weak == nullptr ? polyglue::Status::InvalidArgument : polyglue_weak_release(*weak, nullptr);
}

// Subscribes to the source a ticket holds and puts the subscription in its place. The source is consumed whether or not the subscription succeeds.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_subscribe(polyglue_token* ticket) {
    if (ticket == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::abi::Token subscription{};
    auto status = polyglue_stream_subscribe(*ticket, &subscription, nullptr);
    const auto released = polyglue_stream_release(*ticket, nullptr);

    if (status == polyglue::Status::Ok && released != polyglue::Status::Ok) {
        (void)polyglue_stream_cancel(subscription, nullptr);
        (void)polyglue_stream_release(subscription, nullptr);
        status = released;
    }

    if (status == polyglue::Status::Ok) {
        status = csharp::Attachment::hold(subscription);

        if (status != polyglue::Status::Ok) {
            (void)polyglue_stream_cancel(subscription, nullptr);
            (void)polyglue_stream_release(subscription, nullptr);
        }
    }

    *ticket = status == polyglue::Status::Ok ? subscription : polyglue::abi::Token{};
    return status;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_request(const polyglue_token* subscription, std::uint64_t count) {
    return subscription == nullptr ? polyglue::Status::InvalidArgument : polyglue_stream_request(*subscription, count, nullptr);
}

// Wakes .NET once when the subscription has an event, or when it goes away without one.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_watch(const polyglue_token* subscription, std::intptr_t key) {
    if (subscription == nullptr || key == 0) {
        return polyglue::Status::InvalidArgument;
    }

    auto* watch = new (std::nothrow) csharp::ReadyWatch(key);

    if (watch == nullptr) {
        return polyglue::Status::ResourceExhausted;
    }

    polyglue::abi::Notification notification{watch, csharp::ReadyWatch::notify, csharp::ReadyWatch::destroy};
    const auto status = polyglue_stream_watch(*subscription, &notification, nullptr);

    if (status != polyglue::Status::Ok) {
        delete watch;
    }

    return status;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_cancel(const polyglue_token* subscription) {
    return subscription == nullptr ? polyglue::Status::InvalidArgument : polyglue_stream_cancel(*subscription, nullptr);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_release(const polyglue_token* ticket) {
    return ticket == nullptr ? polyglue::Status::InvalidArgument : polyglue_stream_release(*ticket, nullptr);
}

// Creates a stream for a C# producer in the process runtime and writes its producer and source tickets.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_create(std::uint32_t capacity, polyglue_token* producer, polyglue_token* source) {
    polyglue::abi::Token context{};
    const auto status = polyglue_runtime_context(&context, nullptr);

    if (status != polyglue::Status::Ok) {
        return status;
    }

    return polyglue_stream_create(context, capacity, producer, source, nullptr);
}

// Wakes .NET once when the producer has demand for an item, or when its subscriber goes away.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_producer_watch(const polyglue_token* producer, std::intptr_t key) {
    if (producer == nullptr || key == 0) {
        return polyglue::Status::InvalidArgument;
    }

    auto* watch = new (std::nothrow) csharp::ReadyWatch(key);

    if (watch == nullptr) {
        return polyglue::Status::ResourceExhausted;
    }

    polyglue::abi::Notification notification{watch, csharp::ReadyWatch::notify, csharp::ReadyWatch::destroy};
    const auto status = polyglue_stream_producer_watch(*producer, &notification, nullptr);

    if (status != polyglue::Status::Ok) {
        delete watch;
    }

    return status;
}

// Tells a .NET producer once that its reader left, also while the producer waits for its own source. .NET frees the producer's handle when the watch retires.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_producer_cancel_watch(const polyglue_token* producer, std::intptr_t key) {
    if (producer == nullptr || key == 0) {
        return polyglue::Status::InvalidArgument;
    }

    auto* watch = new (std::nothrow) csharp::CancelWatch(key);

    if (watch == nullptr) {
        return polyglue::Status::ResourceExhausted;
    }

    polyglue::abi::Notification notification{watch, csharp::CancelWatch::notify, csharp::CancelWatch::destroy};
    const auto status = polyglue_stream_producer_cancel_watch(*producer, &notification, nullptr);

    if (status != polyglue::Status::Ok) {
        delete watch;
    }

    return status;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_end(const polyglue_token* producer, polyglue_status status) {
    return producer == nullptr ? polyglue::Status::InvalidArgument : polyglue_stream_end(*producer, status, nullptr);
}

// Ends a stream whose C# producer failed with the message of its exception. Without memory for the message the stream still ends with the status.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_stream_fail(const polyglue_token* producer, polyglue_status status, const std::uint8_t* message, std::size_t messageSize) {
    if (producer == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::abi::ErrorDetails* details = nullptr;
    polyglue_error_details_publish(&details, status, polyglue_error_text(""), polyglue_error_text("provider"), polyglue::abi::BytesView{message, messageSize});
    return details == nullptr ? polyglue_stream_end(*producer, status, nullptr) : polyglue_stream_fail(*producer, details, nullptr);
}
