#ifndef POLYGLUE_WIRE_HOST_REFERENCE_HPP
#define POLYGLUE_WIRE_HOST_REFERENCE_HPP

#include <polyglue/bridge.h>
#include <polyglue/wire.h>

#include <cstdint>
#include <memory>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/bridge/callback-scope.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/status.hpp>
#include <polyglue/wire/convert.hpp>
#include <polyglue/wire/value-type.hpp>
#include <polyglue/wire/writer.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::wire {

// An object of the language, which leaves with its last owner.
class HostReference {
   public:
    HostReference(const abi::WireHost& host, void* object) noexcept : storedHost(host), storedObject(object) {}
    HostReference(const HostReference&) = delete;
    HostReference& operator=(const HostReference&) = delete;

    ~HostReference() {
        if (storedObject != nullptr) {
            storedHost.destroy(storedObject);
        }
    }

    const abi::WireHost* host() const noexcept { return &storedHost; }
    void* object() const noexcept { return storedObject; }

    // The language keeps an object whose owner was never made.
    void abandon() noexcept { storedObject = nullptr; }

    template <typename R, typename... Arguments>
    R call(const char* operation, std::uint32_t method, const Arguments&... arguments) const {
        Writer writer;
        (Convert<Arguments>::write(arguments, writer), ...);
        abi::Reply reply{&ValueType<R>::value, {}};
        abi::WireRequest request{storedObject, method, writer.view(), &reply, {}, nullptr};
        const auto status = storedHost.call(&request);
        const std::unique_ptr<void, abi::Destroy> result(reply.value.data, reply.value.destroy);
        require(operation, status, request.details);

        if constexpr (!std::is_void_v<R>) {
            if (!result) {
                throw detail::Failure::make(Status::InvalidDescriptor, operation, "provider", "The function returned without a result");
            }

            return std::move(*static_cast<R*>(result.get()));
        }
    }

    // The language borrows the arguments until it ends the call, so the call keeps them with the callbacks its caller lends.
    template <typename R, typename... Arguments>
    void start(const char* operation, std::uint32_t method, Completion<R> completion, std::shared_ptr<const bridge::CallbackScope> scope, const Arguments&... arguments) const {
        const auto token = detail::AsyncAbi::token(completion);
        ValueType<R>::bindWriter(token.completion);
        auto kept = std::make_unique<Kept>(std::move(scope));
        (Convert<Arguments>::write(arguments, kept->writer), ...);
        abi::WireRequest request{storedObject, method, kept->writer.view(), nullptr, token, nullptr};
        abi::Payload payload{kept.get(), Kept::destroy, sizeof(Kept) + request.arguments.size};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_async_execution_keep(token.execution, &payload, runtime.details()));
        (void)kept.release();
        const auto status = storedHost.call(&request);
        require(operation, status, request.details);

        // The function that accepts the call finishes it.
        (void)detail::AsyncAbi::release(completion);
    }

   private:
    struct Kept {
        explicit Kept(std::shared_ptr<const bridge::CallbackScope> lent) noexcept : scope(std::move(lent)) {}

        static void POLYGLUE_CALL destroy(void* kept) noexcept { const std::unique_ptr<Kept> owned(static_cast<Kept*>(kept)); }

        const std::shared_ptr<const bridge::CallbackScope> scope;
        Writer writer;
    };

    static void require(const char* operation, abi::Status status, abi::ErrorDetails* details) {
        if (status != Status::Ok) {
            throw detail::Failure::adopt(status, details, operation);
        }

        polyglue_error_details_destroy(details);
    }

    const abi::WireHost& storedHost;
    void* storedObject;
};

}  // namespace polyglue::wire

#endif
