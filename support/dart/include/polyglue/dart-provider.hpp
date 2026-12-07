#ifndef POLYGLUE_DART_PROVIDER_HPP
#define POLYGLUE_DART_PROVIDER_HPP

#include <polyglue/error-details.h>

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/dart-entry.hpp>
#include <polyglue/dart-job.hpp>
#include <span>
#include <string_view>

namespace polyglue::dart {

class Provider {
   public:
    Provider(Attachment* attachment, std::uint32_t key) noexcept : storedAttachment(attachment), storedKey(key) {}

    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        auto* provider = static_cast<Provider*>(cookie);
        auto* attachment = provider->storedAttachment;
        const auto key = provider->storedKey;
        delete provider;
        attachment->notifyAndRemovePending(key);
    }

    // A failure that never reaches Dart names this operation, and a Dart failure publishes its own details through the dispatcher.
    polyglue_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, polyglue_error_details** details, std::string_view operationName) const noexcept {
        if (!Entry::admits(storedAttachment)) {
            polyglue_error_details_publish(details, POLYGLUE_INVALID_STATE, polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()}, polyglue_error_text("entry"), polyglue_error_text("A Dart implementation runs only during a native call its isolate started"));
            return POLYGLUE_INVALID_STATE;
        }

        polyglue_error_details* reported = nullptr;
        const auto status = storedAttachment->invoke(storedKey, operation, input.data(), inputValues, output.data(), outputValues, &reported);
        const std::unique_ptr<polyglue_error_details, decltype(&polyglue_error_details_destroy)> owned(reported, polyglue_error_details_destroy);

        if (status != POLYGLUE_OK && owned) {
            const auto reportedOperation = polyglue_error_details_operation(owned.get());
            const auto reportedPhase = polyglue_error_details_phase(owned.get());
            const auto name = reportedOperation.size != 0 ? reportedOperation : polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()};
            const auto phase = reportedPhase.size != 0 ? reportedPhase : polyglue_error_text("provider");
            polyglue_error_details_publish(details, status, name, phase, polyglue_error_details_message(owned.get()));
        }

        return status;
    }

    template <typename Table, typename Bind>
    static polyglue_status bind(Attachment* attachment, const polyglue_token* control, std::uint32_t key, polyglue_token* output, const Table& table, Bind bindNative) noexcept {
        if (attachment == nullptr || control == nullptr || key == 0 || output == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        if (!attachment->onOwnerThread()) {
            return POLYGLUE_INVALID_STATE;
        }

        auto* provider = new (std::nothrow) Provider(attachment, key);

        if (provider == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        attachment->addPending();
        const auto status = bindNative(*control, &table, provider, Provider::destroy, output);

        if (status != POLYGLUE_OK) {
            delete provider;
            attachment->discardPending();
            return status;
        }

        return POLYGLUE_OK;
    }

    // Hands an async operation to the isolate. Native code may start it on any thread, so the Dart implementation runs later on the isolate's event loop.
    polyglue_status enqueue(std::unique_ptr<Job> job) const noexcept {
        job->bind(storedAttachment, storedKey);

        if (!storedAttachment->enqueue(job.get())) {
            return POLYGLUE_CLOSED_CONTEXT;
        }

        (void)job.release();
        return POLYGLUE_OK;
    }

   private:
    Attachment* storedAttachment;
    std::uint32_t storedKey;
};

}  // namespace polyglue::dart

#endif
