#ifndef POLYGLUE_DART_PROVIDER_HPP
#define POLYGLUE_DART_PROVIDER_HPP

#include <new>
#include <polyglue/dart-entry.hpp>
#include <span>

namespace polyglue::dart {

class Provider {
   public:
    Provider(Attachment* attachment, std::uint32_t key) noexcept : attachment_(attachment), key_(key) {}

    static void PG_CALL destroy(void* cookie) noexcept {
        auto* provider = static_cast<Provider*>(cookie);
        auto* attachment = provider->attachment_;
        const auto key = provider->key_;
        delete provider;
        attachment->notify_and_remove_pending(key);
    }

    pg_status call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const ByteValues* input_values = nullptr, ByteValues* output_values = nullptr) const noexcept {
        if (!Entry::admits(attachment_)) {
            return PG_INVALID_STATE;
        }

        return attachment_->invoke(key_, operation, input.data(), input_values, output.data(), output_values);
    }

   private:
    Attachment* attachment_;
    std::uint32_t key_;
};

template <typename Table, typename Bind>
pg_status bind(Attachment* attachment, const pg_token* control, std::uint32_t key, pg_token* output, const Table& table, Bind bind_native) noexcept {
    if (attachment == nullptr || control == nullptr || key == 0 || output == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    if (!attachment->on_owner_thread()) {
        return PG_INVALID_STATE;
    }

    auto* provider = new (std::nothrow) Provider(attachment, key);

    if (provider == nullptr) {
        return PG_RESOURCE_EXHAUSTED;
    }

    attachment->add_pending();
    const auto status = bind_native(*control, &table, provider, Provider::destroy, output);

    if (status != PG_OK) {
        delete provider;
        attachment->discard_pending();
        return status;
    }

    return PG_OK;
}

inline pg_status retain(const pg_token* owner, pg_token* output, pg_contract_id contract, std::uint32_t table_size) noexcept {
    if (owner == nullptr || output == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    pg_provider_call call{};
    const auto entered = pg_provider_enter(*owner, contract, table_size, &call);

    if (entered != PG_OK) {
        return entered;
    }

    const auto left = pg_provider_leave(call.pin);

    if (left != PG_OK) {
        return left;
    }

    return pg_provider_retain(*owner, output);
}

}  // namespace polyglue::dart

#endif
