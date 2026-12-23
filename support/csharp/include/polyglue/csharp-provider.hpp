#ifndef POLYGLUE_CSHARP_PROVIDER_HPP
#define POLYGLUE_CSHARP_PROVIDER_HPP

#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/csharp-attachment.hpp>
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
    Status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, abi::ErrorDetails** details, std::string_view operationName) const noexcept {
        const auto status = Host::dispatch(storedKey, operation, input.data(), inputValues, output.data(), outputValues);

        if (status != Status::Ok) {
            const abi::BytesView name{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()};
            polyglue_error_details_publish(details, status, name, polyglue_error_text("provider"), polyglue_error_text("The C# implementation failed"));
        }

        return status;
    }

    // Hands an async operation to the C# implementation. A job C# did not take ends here, with CANCELLED when the caller already cancelled it, so the operation always settles.
    Status start(std::uint32_t operation, std::span<const std::uint64_t> input, const detail::ByteValues* inputValues, Job* job) const noexcept {
        if (job == nullptr) {
            return Status::ResourceExhausted;
        }

        if (job->cancelled()) {
            (void)Job::end(job, Status::Cancelled);
            return Status::Ok;
        }

        const auto started = Host::start(storedKey, operation, input.data(), inputValues, job);

        if (started != Status::Ok) {
            (void)Job::end(job, started);
        }

        return Status::Ok;
    }

    // Binds a managed implementation in the attachment of .NET. Native code owns the key from here on, so every failure frees the managed handle too.
    template <typename Table, typename Bind>
    static abi::Status bind(std::intptr_t key, abi::Token* output, const Table& table, Bind bindNative) noexcept {
        if (key == 0) {
            return Status::InvalidArgument;
        }

        if (output == nullptr) {
            Host::release(key);
            return Status::InvalidArgument;
        }

        abi::Token scope{};
        const auto opened = Attachment::scope(scope);

        if (opened != Status::Ok) {
            Host::release(key);
            return opened;
        }

        auto* provider = new (std::nothrow) Provider(key);

        if (provider == nullptr) {
            Host::release(key);
            return Status::ResourceExhausted;
        }

        *output = {};
        const auto status = bindNative(scope, &table, provider, Provider::destroy, output);

        if (status != Status::Ok) {
            delete provider;
            Host::release(key);
        }

        return status;
    }

    // Puts a managed implementation in a service slot. The slot keeps its own reference, so the bound owner is released here.
    template <typename Table, typename Bind>
    static abi::Status set(std::intptr_t key, const Table& table, Bind bindNative, abi::ServiceKey service) noexcept {
        abi::Token owner{};
        const auto bound = bind(key, &owner, table, bindNative);

        if (bound != Status::Ok) {
            return bound;
        }

        const auto status = polyglue_service_set(service, owner, nullptr);
        const auto released = polyglue_provider_release(owner, nullptr);
        return status != Status::Ok ? status : released;
    }

   private:
    std::intptr_t storedKey;
};

}  // namespace polyglue::csharp

#endif
