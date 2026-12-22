#ifndef POLYGLUE_DART_CREATORS_HPP
#define POLYGLUE_DART_CREATORS_HPP

#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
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
        Declaration(abi::ServiceKey key, const char* implementation) noexcept {
            polyglue_service_declare(key, abi::serviceLanguageDart, {reinterpret_cast<const std::uint8_t*>(implementation), std::strlen(implementation)}, nullptr);
            polyglue_service_bind_creator(abi::serviceLanguageDart, nullptr, create, nullptr);
        }
    };

    // Binds the provider of a named class for the isolate that first used its module. The class is built on that isolate at the first call that reaches the provider.
    template <typename Table, typename Bind>
    static Status offer(Attachment* attachment, std::uint32_t key, const Table& table, Bind bindNative, abi::ServiceKey service) noexcept {
        if (attachment == nullptr) {
            return Status::InvalidArgument;
        }

        // The isolate offers its classes, from whichever thread of the pool runs it now.
        attachment->follow();
        const auto scope = attachment->scope();
        abi::Token owner{};
        const auto bound = Provider::bind(attachment, &scope, key, &owner, table, bindNative);
        return bound != Status::Ok ? bound : keep(attachment, service, owner);
    }

    // Releases the providers an isolate offered and lets a later call create each service it filled again. The isolate's services were cleared when its scope closed.
    static Status withdraw(Attachment* attachment) noexcept {
        std::vector<Offer> withdrawn;

        {
            const std::lock_guard lock(mutex());
            auto& all = offers();
            const auto kept = std::stable_partition(all.begin(), all.end(), [attachment](const Offer& entry) { return entry.attachment != attachment; });

            try {
                withdrawn.assign(std::make_move_iterator(kept), std::make_move_iterator(all.end()));
            } catch (const std::bad_alloc&) {
                return Status::ResourceExhausted;
            }

            all.erase(kept, all.end());
        }

        auto status = Status::Ok;

        for (const auto& entry : withdrawn) {
            const auto reset = entry.filled ? static_cast<Status>(polyglue_service_reset_creation(entry.key, nullptr)) : Status::Ok;
            const auto released = static_cast<Status>(polyglue_provider_release(entry.provider, nullptr));
            status = status != Status::Ok ? status : reset != Status::Ok ? reset
                                                                         : released;
        }

        return status;
    }

   private:
    struct Offer {
        Attachment* attachment;
        abi::ServiceKey key;
        abi::Token provider;
        std::string identity;
        bool filled;
    };

    // Keeps the provider an isolate bound for a named class until the isolate withdraws it. The offer owns the provider reference.
    static Status keep(Attachment* attachment, abi::ServiceKey key, abi::Token provider) noexcept {
        try {
            const std::lock_guard lock(mutex());
            offers().push_back({attachment, key, provider, std::string(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size)), false});
            return Status::Ok;
        } catch (const std::bad_alloc&) {
            polyglue_provider_release(provider, nullptr);
            return Status::ResourceExhausted;
        }
    }

    static abi::Status POLYGLUE_CALL create(void*, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) {
        try {
            return createOffered(key, implementation, details);
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }
    }

    static Status createOffered(abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) {
        const std::string identity(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size));
        abi::Token provider{};
        auto status = Status::NotReady;

        {
            const std::lock_guard lock(mutex());

            for (auto& entry : offers()) {
                if (entry.identity == identity) {
                    status = static_cast<Status>(polyglue_provider_retain(entry.provider, &provider, nullptr));
                    entry.filled = status == Status::Ok;
                    break;
                }
            }
        }

        if (status == Status::NotReady) {
            const auto dot = identity.rfind('.');
            const std::string name(reinterpret_cast<const char*>(implementation.data), static_cast<std::size_t>(implementation.size));
            const auto message = identity.substr(dot + 1) + " is implemented in Dart by " + name + ", and no Dart isolate has used module " + identity.substr(0, dot) + " yet. Use the module from Dart before native code calls this service, or set the service in its slot";
            polyglue_error_details_create(Status::NotReady, key.identity, polyglue_error_text("create"), {reinterpret_cast<const std::uint8_t*>(message.data()), message.size()}, details);
            return Status::NotReady;
        }

        if (status != Status::Ok) {
            return status;
        }

        const auto published = static_cast<Status>(polyglue_service_set(key, provider, nullptr));
        const auto released = static_cast<Status>(polyglue_provider_release(provider, nullptr));
        return published != Status::Ok ? published : released;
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
