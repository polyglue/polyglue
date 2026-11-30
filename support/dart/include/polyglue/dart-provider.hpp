#ifndef POLYGLUE_DART_PROVIDER_HPP
#define POLYGLUE_DART_PROVIDER_HPP

#include <new>
#include <polyglue/dart-entry.hpp>
#include <span>

namespace polyglue::dart {

class Provider {
   public:
    Provider(Attachment* attachment, std::uint32_t key) noexcept : stored_attachment(attachment), stored_key(key) {}

    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        auto* provider = static_cast<Provider*>(cookie);
        auto* attachment = provider->stored_attachment;
        const auto key = provider->stored_key;
        delete provider;
        attachment->notify_and_remove_pending(key);
    }

    polyglue_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const ByteValues* input_values = nullptr, ByteValues* output_values = nullptr) const noexcept {
        if (!Entry::admits(stored_attachment)) {
            return POLYGLUE_INVALID_STATE;
        }

        return stored_attachment->invoke(stored_key, operation, input.data(), input_values, output.data(), output_values);
    }

   private:
    Attachment* stored_attachment;
    std::uint32_t stored_key;
};

template <typename Table, typename Bind>
polyglue_status bind(Attachment* attachment, const polyglue_token* control, std::uint32_t key, polyglue_token* output, const Table& table, Bind bind_native) noexcept {
    if (attachment == nullptr || control == nullptr || key == 0 || output == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!attachment->on_owner_thread()) {
        return POLYGLUE_INVALID_STATE;
    }

    auto* provider = new (std::nothrow) Provider(attachment, key);

    if (provider == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    attachment->add_pending();
    const auto status = bind_native(*control, &table, provider, Provider::destroy, output);

    if (status != POLYGLUE_OK) {
        delete provider;
        attachment->discard_pending();
        return status;
    }

    return POLYGLUE_OK;
}

inline polyglue_status retain(const polyglue_token* owner, polyglue_token* output, polyglue_contract_id contract, std::uint32_t table_size) noexcept {
    if (owner == nullptr || output == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_provider_call call{};
    const auto entered = polyglue_provider_enter(*owner, contract, table_size, &call);

    if (entered != POLYGLUE_OK) {
        return entered;
    }

    const auto left = polyglue_provider_leave(call.pin);

    if (left != POLYGLUE_OK) {
        return left;
    }

    return polyglue_provider_retain(*owner, output);
}

}  // namespace polyglue::dart

#endif
