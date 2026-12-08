#include <polyglue/async.h>
#include <polyglue/cancellation.h>
#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <cstddef>
#include <cstdlib>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/csharp-cancel-watch.hpp>
#include <polyglue/csharp-host.hpp>

namespace polyglue::csharp {

// Tells .NET that an async operation it started has settled. The notification retires once, when the operation completes or fails.
class AsyncWatch {
   public:
    explicit AsyncWatch(std::intptr_t key) noexcept : storedKey(key) {}

    static void POLYGLUE_CALL notify(void*) noexcept {}

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        auto* watch = static_cast<AsyncWatch*>(data);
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
    return 5;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_attach(csharp::Dispatch dispatch, csharp::Start start, csharp::Release release, csharp::Ready ready, csharp::Signal signal, csharp::Create create) {
    return csharp::Host::attach(dispatch, start, release, ready, signal, create);
}

// Ends an async operation C# started, once its task finished. The words C# wrote into the job's output are its result.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_job_finish(csharp::Job* job, polyglue_status status) {
    return job == nullptr ? POLYGLUE_INVALID_ARGUMENT : csharp::Job::end(job, status);
}

// Tells a .NET token source when the caller of an async operation C# runs cancels it. Ending the job retires the watch, and .NET frees the source's handle then.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_job_watch(const csharp::Job* job, std::intptr_t key) {
    if (job == nullptr || key == 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    auto* watch = new (std::nothrow) csharp::CancelWatch(key);

    if (watch == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    polyglue_notification notification{watch, csharp::CancelWatch::notify, csharp::CancelWatch::destroy};
    const auto status = polyglue_async_execution_watch(job->execution(), &notification);

    if (status != POLYGLUE_OK) {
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
    return sizeof(polyglue_token);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_provider_release(const polyglue_token* owner) {
    return owner == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_provider_release(*owner);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_provider_retain(const polyglue_token* borrowed, polyglue_token* retained) {
    return borrowed == nullptr || retained == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_provider_retain(*borrowed, retained);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue::detail::ByteValues* POLYGLUE_CALL polyglue_csharp_values_create(std::uint32_t count) {
    return polyglue::detail::ByteValues::create(count).release();
}

extern "C" POLYGLUE_CSHARP_EXPORT void POLYGLUE_CALL polyglue_csharp_values_release(polyglue::detail::ByteValues* values) {
    delete values;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_values_allocate(polyglue::detail::ByteValues* values, std::uint32_t index, std::uint64_t size, polyglue_bytes_view* output) {
    return values == nullptr || output == nullptr ? POLYGLUE_INVALID_ARGUMENT : values->allocate(index, size, *output);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_values_read(const polyglue::detail::ByteValues* values, std::uint32_t index, polyglue_bytes_view* output) {
    if (values == nullptr || output == nullptr || !values->has(index)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    *output = values->view(index);
    return POLYGLUE_OK;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_async_watch(const polyglue_token* operation, std::intptr_t key) {
    if (operation == nullptr || key == 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    auto* watch = new (std::nothrow) csharp::AsyncWatch(key);

    if (watch == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    polyglue_notification notification{watch, csharp::AsyncWatch::notify, csharp::AsyncWatch::destroy};
    const auto status = polyglue_async_watch(*operation, &notification);

    if (status != POLYGLUE_OK) {
        delete watch;
    }

    return status;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_async_cancel(const polyglue_token* operation) {
    return operation == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_async_cancel(*operation);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_async_release(const polyglue_token* operation) {
    return operation == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_async_operation_release(*operation);
}

// A .NET token that a call lends to native code is linked to a source of the process runtime.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_source_create(polyglue_token* source) {
    if (source == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token context{};
    const auto status = polyglue_runtime_context(&context);
    return status == POLYGLUE_OK ? polyglue_cancel_source_create(context, source) : status;
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_source_token(const polyglue_token* source, polyglue_token* token) {
    return source == nullptr || token == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_cancel_source_token(*source, token);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_source_request(const polyglue_token* source) {
    return source == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_cancel_source_request(*source);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_source_release(const polyglue_token* source) {
    return source == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_cancel_source_release(*source);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_token_requested(const polyglue_token* token, std::uint8_t* requested) {
    return token == nullptr || requested == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_cancel_token_requested(*token, requested);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_token_release(const polyglue_token* token) {
    return token == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_cancel_token_release(*token);
}

// A C# implementation observes the token native code lent it, and .NET runs the observer when the token is cancelled.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_token_subscribe(const polyglue_token* token, std::intptr_t key, polyglue_token* observer) {
    if (token == nullptr || key == 0 || observer == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    auto* watch = new (std::nothrow) csharp::CancelWatch(key);

    if (watch == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    polyglue_notification notification{watch, csharp::CancelWatch::notify, csharp::CancelWatch::destroy};
    const auto status = polyglue_cancel_token_subscribe(*token, &notification, observer);

    if (status != POLYGLUE_OK) {
        delete watch;
    }

    return status;
}

// Stops a service observation. A signal already running finishes, and .NET frees the observation's handle after it.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_service_observation_close(const polyglue_token* observation) {
    return observation == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_service_observation_close(*observation);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_cancel_observer_release(const polyglue_token* observer) {
    return observer == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_cancel_observer_release(*observer);
}

extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_error_message(const polyglue_error_details* details, polyglue_bytes_view* message) {
    if (details == nullptr || message == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *message = polyglue_error_details_message(details);
    return POLYGLUE_OK;
}

// A C# creation that fails publishes its message for the caller that found the service slot empty.
extern "C" POLYGLUE_CSHARP_EXPORT polyglue_status POLYGLUE_CALL polyglue_csharp_error_create(polyglue_status status, const std::uint8_t* operation, std::size_t operationSize, const std::uint8_t* message, std::size_t messageSize, polyglue_error_details** details) {
    const polyglue_bytes_view phase{reinterpret_cast<const std::uint8_t*>("create"), 6};
    return polyglue_error_details_create(status, {operation, operationSize}, phase, {message, messageSize}, details);
}

extern "C" POLYGLUE_CSHARP_EXPORT void POLYGLUE_CALL polyglue_csharp_error_release(polyglue_error_details* details) {
    polyglue_error_details_destroy(details);
}
