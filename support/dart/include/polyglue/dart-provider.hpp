#ifndef POLYGLUE_DART_PROVIDER_HPP
#define POLYGLUE_DART_PROVIDER_HPP

#include <memory>
#include <new>
#include <polyglue/dart-entry.hpp>
#include <polyglue/dart-job.hpp>
#include <span>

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

    polyglue_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues = nullptr, detail::ByteValues* outputValues = nullptr) const noexcept {
        if (!Entry::admits(storedAttachment)) {
            return POLYGLUE_INVALID_STATE;
        }

        return storedAttachment->invoke(storedKey, operation, input.data(), inputValues, output.data(), outputValues);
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
        storedAttachment->enqueue(job.release());
        return POLYGLUE_OK;
    }

   private:
    Attachment* storedAttachment;
    std::uint32_t storedKey;
};

}  // namespace polyglue::dart

#endif
