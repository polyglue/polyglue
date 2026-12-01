#ifndef POLYGLUE_DART_PROVIDER_HPP
#define POLYGLUE_DART_PROVIDER_HPP

#include <new>
#include <polyglue/dart-entry.hpp>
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

    polyglue_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const ByteValues* inputValues = nullptr, ByteValues* outputValues = nullptr) const noexcept {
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

    static polyglue_status retain(const polyglue_token* owner, polyglue_token* output, polyglue_contract_id contract, std::uint32_t tableSize) noexcept {
        if (owner == nullptr || output == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_provider_call call{};
        const auto entered = polyglue_provider_enter(*owner, contract, tableSize, &call);

        if (entered != POLYGLUE_OK) {
            return entered;
        }

        const auto left = polyglue_provider_leave(call.pin);

        if (left != POLYGLUE_OK) {
            return left;
        }

        return polyglue_provider_retain(*owner, output);
    }

   private:
    Attachment* storedAttachment;
    std::uint32_t storedKey;
};

}  // namespace polyglue::dart

#endif
