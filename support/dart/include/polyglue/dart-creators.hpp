#ifndef POLYGLUE_DART_CREATORS_HPP
#define POLYGLUE_DART_CREATORS_HPP

#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <cstring>
#include <mutex>
#include <new>
#include <polyglue/dart-attachment.hpp>
#include <polyglue/dart-provider.hpp>
#include <string>
#include <utility>
#include <vector>

namespace polyglue::dart {

// Creates the Dart implementations the IDL names. When an isolate first uses a module, it offers a provider for each named class, and the class is built on that isolate at the first call that reaches it. The first call through an empty service slot sets the provider the first offering isolate bound. When that isolate closes its services, the offers it made are withdrawn and its services can be created again by another isolate.
class Creators {
   public:
    // One generated declaration, constructed while the app binary loads. A declaration that cannot be recorded leaves its service without one, so its first call fails with MissingService.
    class Declaration {
       public:
        Declaration(polyglue_service_key key, const char* implementation) noexcept {
            polyglue_service_declare(key, POLYGLUE_SERVICE_LANGUAGE_DART, {reinterpret_cast<const std::uint8_t*>(implementation), std::strlen(implementation)});
            polyglue_service_bind_creator(POLYGLUE_SERVICE_LANGUAGE_DART, nullptr, create);
        }
    };

    // Binds the provider of a named class for the isolate that first used its module. The class is built on that isolate at the first call that reaches the provider.
    template <typename Table, typename Bind>
    static polyglue_status offer(Attachment* attachment, std::uint32_t key, const Table& table, Bind bindNative, polyglue_service_key service) noexcept {
        if (attachment == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto scope = attachment->scope();
        polyglue_token owner{};
        const auto bound = Provider::bind(attachment, &scope, key, &owner, table, bindNative);
        return bound != POLYGLUE_OK ? bound : keep(attachment, service, owner);
    }

    // Releases the providers an isolate offered and lets a later call create each service it filled again. The isolate's services were cleared when its scope closed.
    static polyglue_status withdraw(Attachment* attachment) noexcept {
        std::vector<Offer> withdrawn;

        {
            const std::lock_guard lock(mutex());
            auto& all = offers();
            const auto kept = std::stable_partition(all.begin(), all.end(), [attachment](const Offer& entry) { return entry.attachment != attachment; });

            try {
                withdrawn.assign(std::make_move_iterator(kept), std::make_move_iterator(all.end()));
            } catch (const std::bad_alloc&) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }

            all.erase(kept, all.end());
        }

        auto status = POLYGLUE_OK;

        for (const auto& entry : withdrawn) {
            const auto reset = entry.filled ? polyglue_service_reset_creation(entry.key) : POLYGLUE_OK;
            const auto released = polyglue_provider_release(entry.provider);
            status = status != POLYGLUE_OK ? status : reset != POLYGLUE_OK ? reset : released;
        }

        return status;
    }

   private:
    struct Offer {
        Attachment* attachment;
        polyglue_service_key key;
        polyglue_token provider;
        std::string identity;
        bool filled;
    };

    // Keeps the provider an isolate bound for a named class until the isolate withdraws it. The offer owns the provider reference.
    static polyglue_status keep(Attachment* attachment, polyglue_service_key key, polyglue_token provider) noexcept {
        try {
            const std::lock_guard lock(mutex());
            offers().push_back({attachment, key, provider, std::string(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size)), false});
            return POLYGLUE_OK;
        } catch (const std::bad_alloc&) {
            polyglue_provider_release(provider);
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }

    static polyglue_status POLYGLUE_CALL create(void*, polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details) {
        try {
            return createOffered(key, implementation, details);
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }

    static polyglue_status createOffered(polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details) {
        const std::string identity(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size));
        polyglue_token provider{};
        auto status = POLYGLUE_NOT_READY;

        {
            const std::lock_guard lock(mutex());

            for (auto& entry : offers()) {
                if (entry.identity == identity) {
                    status = polyglue_provider_retain(entry.provider, &provider);
                    entry.filled = status == POLYGLUE_OK;
                    break;
                }
            }
        }

        if (status == POLYGLUE_NOT_READY) {
            const auto dot = identity.rfind('.');
            const std::string name(reinterpret_cast<const char*>(implementation.data), static_cast<std::size_t>(implementation.size));
            const auto message = identity.substr(dot + 1) + " is implemented in Dart by " + name + ", and no Dart isolate has used module " + identity.substr(0, dot) + " yet. Use the module from Dart before native code calls this service, or set the service in its slot";
            polyglue_error_details_create(POLYGLUE_NOT_READY, key.identity, polyglue_error_text("create"), {reinterpret_cast<const std::uint8_t*>(message.data()), message.size()}, details);
            return POLYGLUE_NOT_READY;
        }

        if (status != POLYGLUE_OK) {
            return status;
        }

        const auto published = polyglue_service_set(key, provider);
        const auto released = polyglue_provider_release(provider);
        return published != POLYGLUE_OK ? published : released;
    }

    static std::mutex& mutex() noexcept {
        static std::mutex stored;
        return stored;
    }

    static std::vector<Offer>& offers() noexcept {
        static std::vector<Offer> stored;
        return stored;
    }
};

}  // namespace polyglue::dart

#endif
