#ifndef POLYGLUE_CSHARP_PROVIDER_HPP
#define POLYGLUE_CSHARP_PROVIDER_HPP

#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/csharp-host.hpp>
#include <span>
#include <string_view>

namespace polyglue::csharp {

// A C# implementation bound to a C table. The key is the GCHandle that keeps the managed object alive until native code destroys the provider.
class Provider {
   public:
    explicit Provider(std::intptr_t key) noexcept : storedKey(key) {}

    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        auto* provider = static_cast<Provider*>(cookie);
        const auto key = provider->storedKey;
        delete provider;
        Host::release(key);
    }

    // A failure of the C# implementation names this operation in the error details the caller reads.
    polyglue_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, polyglue_error_details** details, std::string_view operationName) const noexcept {
        const auto status = Host::dispatch(storedKey, operation, input.data(), inputValues, output.data(), outputValues);

        if (status != POLYGLUE_OK) {
            const polyglue_bytes_view name{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()};
            polyglue_error_details_publish(details, status, name, polyglue_error_text("provider"), polyglue_error_text("The C# implementation failed"));
        }

        return status;
    }

    // Hands an async operation to the C# implementation. A job C# did not take ends here, with CANCELLED when the caller already cancelled it, so the operation always settles.
    polyglue_status start(std::uint32_t operation, std::span<const std::uint64_t> input, const detail::ByteValues* inputValues, Job* job) const noexcept {
        if (job == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        if (job->cancelled()) {
            (void)Job::end(job, POLYGLUE_CANCELLED);
            return POLYGLUE_OK;
        }

        const auto started = Host::start(storedKey, operation, input.data(), inputValues, job);

        if (started != POLYGLUE_OK) {
            (void)Job::end(job, started);
        }

        return POLYGLUE_OK;
    }

    // Binds a managed implementation on the process runtime. Native code owns the key from here on, so every failure frees the managed handle too.
    template <typename Table, typename Bind>
    static polyglue_status bind(std::intptr_t key, polyglue_token* output, const Table& table, Bind bindNative) noexcept {
        if (key == 0) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        if (output == nullptr) {
            Host::release(key);
            return POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_token context{};
        const auto runtime = polyglue_runtime_context(&context);

        if (runtime != POLYGLUE_OK) {
            Host::release(key);
            return runtime;
        }

        auto* provider = new (std::nothrow) Provider(key);

        if (provider == nullptr) {
            Host::release(key);
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        *output = {};
        const auto status = bindNative(context, &table, provider, Provider::destroy, output);

        if (status != POLYGLUE_OK) {
            delete provider;
            Host::release(key);
        }

        return status;
    }

    // Puts a managed implementation in a service slot. The slot keeps its own reference, so the bound owner is released here.
    template <typename Table, typename Bind>
    static polyglue_status set(std::intptr_t key, const Table& table, Bind bindNative, polyglue_service_key service) noexcept {
        polyglue_token owner{};
        const auto bound = bind(key, &owner, table, bindNative);

        if (bound != POLYGLUE_OK) {
            return bound;
        }

        const auto status = polyglue_service_set(service, owner);
        const auto released = polyglue_provider_release(owner);
        return status != POLYGLUE_OK ? status : released;
    }

   private:
    std::intptr_t storedKey;
};

}  // namespace polyglue::csharp

#endif
