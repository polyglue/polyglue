#ifndef POLYGLUE_DART_OFFERS_HPP
#define POLYGLUE_DART_OFFERS_HPP

#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <mutex>
#include <new>
#include <polyglue/dart/attachment.hpp>
#include <string>
#include <string_view>
#include <vector>

namespace polyglue::dart {

// The Dart classes the IDL names. An isolate offers a provider for each one when it first uses their module, and Dart builds the class at the first call that reaches it. The first call through an empty service slot sets the provider the first isolate offered. When that isolate closes, its offers leave and another isolate can create its services again.
class Offers {
   public:
    Offers() = delete;

    // The offer owns the provider until the isolate withdraws it.
    static Status add(const Attachment& attachment, abi::ServiceKey key, abi::Token provider) noexcept {
        const auto bound = static_cast<Status>(polyglue_service_bind_creator(abi::serviceLanguageDart, nullptr, create, nullptr));

        if (bound != Status::Ok) {
            return bound;
        }

        try {
            const std::lock_guard lock(mutex());
            all().push_back({&attachment, key, provider, false});
            return Status::Ok;
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }
    }

    // Releases the providers an isolate offered and lets a later call create each service it filled again. The services of the isolate were cleared when its attachment closed.
    static Status withdraw(const Attachment& attachment) noexcept {
        std::vector<Offer> withdrawn;

        try {
            const std::lock_guard lock(mutex());
            const auto kept = std::stable_partition(all().begin(), all().end(), [&attachment](const Offer& offer) { return offer.attachment != &attachment; });
            withdrawn.assign(kept, all().end());
            all().erase(kept, all().end());
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }

        auto result = Status::Ok;

        for (const auto& offer : withdrawn) {
            const auto reset = offer.filled ? static_cast<Status>(polyglue_service_reset_creation(offer.key, nullptr)) : Status::Ok;
            const auto released = static_cast<Status>(polyglue_provider_release(offer.provider, nullptr));

            if (result == Status::Ok) {
                result = reset != Status::Ok ? reset : released;
            }
        }

        return result;
    }

   private:
    // The identity of the key is text of the app binary, which lives as long as the process.
    struct Offer {
        const Attachment* attachment;
        abi::ServiceKey key;
        abi::Token provider;
        bool filled;
    };

    static std::string_view text(abi::BytesView view) noexcept { return {reinterpret_cast<const char*>(view.data), static_cast<std::size_t>(view.size)}; }

    static abi::Status POLYGLUE_CALL create(void*, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) noexcept {
        abi::Token provider{};
        const auto status = retain(key, provider);

        if (status == Status::NotReady) {
            return refuse(text(key.identity), text(implementation), details);
        }

        if (status != Status::Ok) {
            return status;
        }

        const auto published = static_cast<Status>(polyglue_service_set(key, provider, nullptr));
        const auto released = static_cast<Status>(polyglue_provider_release(provider, nullptr));
        return published != Status::Ok ? published : released;
    }

    static Status retain(abi::ServiceKey key, abi::Token& provider) noexcept {
        const std::lock_guard lock(mutex());
        const auto offer = std::ranges::find_if(all(), [&key](const Offer& entry) { return text(entry.key.identity) == text(key.identity); });

        if (offer == all().end()) {
            return Status::NotReady;
        }

        const auto status = static_cast<Status>(polyglue_provider_retain(offer->provider, &provider, nullptr));
        offer->filled = status == Status::Ok;
        return status;
    }

    static Status refuse(std::string_view identity, std::string_view implementation, abi::ErrorDetails** details) noexcept {
        try {
            const auto dot = identity.rfind('.');
            const auto message = std::string(identity.substr(dot + 1)) + " is implemented in Dart by " + std::string(implementation) + ", and no Dart isolate has used module " + std::string(identity.substr(0, dot)) + " yet. Use the module from Dart before native code calls this service, or set the service in its slot";
            polyglue_error_details_publish(details, Status::NotReady, {reinterpret_cast<const std::uint8_t*>(identity.data()), identity.size()}, polyglue_text("create"), polyglue_text(message.c_str()));
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }

        return Status::NotReady;
    }

    static std::mutex& mutex() noexcept {
        static std::mutex stored;
        return stored;
    }

    static std::vector<Offer>& all() noexcept {
        static std::vector<Offer> stored;
        return stored;
    }
};

}  // namespace polyglue::dart

#endif
