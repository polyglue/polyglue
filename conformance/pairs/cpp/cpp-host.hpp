#ifndef CONFORMANCE_PAIRS_CPP_HOST_HPP
#define CONFORMANCE_PAIRS_CPP_HOST_HPP

#include <cstdint>
#include <memory>
#include <polyglue/host-attachment.hpp>
#include <stdexcept>
#include <string>
#include <utility>

#include "cpp-clerk.hpp"
#include "cpp-recorder.hpp"
#include "cpp-slot-consumer.hpp"
#include "pairs.hpp"

namespace conformance::pairs {

// C++ as a host with an attachment of its own, and as the caller of a clerk whose host detaches.
class CppHost {
   public:
    static void attach() {
        polyglue_token scope{};
        polyglue_token clerk{};
        expect(attachment().scope(nullptr, scope));
        clerk = polyglue::detail::ServiceTraits<Clerk>::bind(scope, std::make_shared<CppClerk>(9));
        const auto status = polyglue_service_set(polyglue::detail::ServiceTraits<Clerk>::key(), clerk, nullptr);
        polyglue_provider_release(clerk, nullptr);
        expect(static_cast<polyglue::Status>(status));
    }

    static void detach() { expect(attachment().close(10000)); }

    static void meet(const std::string& provider) {
        met() = polyglue::ServiceRegistry::get<Clerk>();

        if (met()->name() != provider + ":9") {
            throw std::runtime_error("The clerk of " + provider + " is not in the slot");
        }
    }

    static void miss(const std::string& provider) {
        const auto clerk = std::exchange(met(), nullptr);
        CppRecorder(provider).require(CppSlotConsumer::isEmpty(*clerk), "services.slot.host-detach", "input-output");
    }

   private:
    static polyglue::detail::HostAttachment& attachment() {
        static polyglue::detail::HostAttachment attachment(isCurrent);
        return attachment;
    }

    static std::shared_ptr<Clerk>& met() {
        static std::shared_ptr<Clerk> clerk;
        return clerk;
    }

    static std::uint8_t POLYGLUE_CALL isCurrent(void*) noexcept { return 1; }

    static void expect(polyglue::Status status) {
        if (status != polyglue::Status::Ok) {
            throw polyglue::RuntimeError(status);
        }
    }
};

}  // namespace conformance::pairs

#endif
