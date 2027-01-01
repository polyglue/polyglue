#ifndef CONFORMANCE_PAIRS_CPP_HOST_HPP
#define CONFORMANCE_PAIRS_CPP_HOST_HPP

#include <cstdint>
#include <memory>
#include <pairs/BufferPartner.hpp>
#include <pairs/Clerk.hpp>
#include <pairs/FlowPartner.hpp>
#include <pairs/Roster.hpp>
#include <pairs/TravelPartner.hpp>
#include <polyglue/host-attachment.hpp>
#include <polyglue/service-registry.hpp>
#include <stdexcept>
#include <string>
#include <utility>

#include "cpp-buffer-consumer.hpp"
#include "cpp-buffer-partner.hpp"
#include "cpp-clerk.hpp"
#include "cpp-consumer.hpp"
#include "cpp-flow-consumer.hpp"
#include "cpp-flow-partner.hpp"
#include "cpp-model-consumer.hpp"
#include "cpp-model-partner.hpp"
#include "cpp-object-consumer.hpp"
#include "cpp-object-partner.hpp"
#include "cpp-partner.hpp"
#include "cpp-recorder.hpp"
#include "cpp-slot-consumer.hpp"
#include "cpp-slot-partner.hpp"
#include "cpp-stamp-consumer.hpp"
#include "cpp-stamp-partner.hpp"
#include "cpp-travel-consumer.hpp"
#include "cpp-travel-partner.hpp"

namespace conformance::pairs {

// C++ as a host with an attachment of its own, and as the caller of a clerk whose host detaches.
class CppHost {
   public:
    static bool run(const std::string& action, const std::string& other) {
        if (action == "join") {
            join(other);
        } else if (action == "verify") {
            verify(other);
        } else if (action == "attach") {
            attach();
        } else if (action == "detach") {
            detach();
        } else if (action == "meet") {
            meet(other);
        } else if (action == "miss") {
            miss(other);
        } else {
            throw std::invalid_argument("C++ has no action " + action);
        }

        return true;
    }

   private:
    static void join(const std::string& host) {
        Roster::join(host, std::make_shared<CppPartner>());
        Roster::joinStamps(host, std::make_shared<CppStampPartner>());
        Roster::joinModels(host, std::make_shared<CppModelPartner>());
        Roster::joinObjects(host, std::make_shared<CppObjectPartner>());
        Roster::joinFlows(host, std::make_shared<CppFlowPartner>());
        Roster::joinBuffers(host, std::make_shared<CppBufferPartner>());
        Roster::joinSlots(host, std::make_shared<CppSlotPartner>());
        Roster::joinTravels(host, std::make_shared<CppTravelPartner>());
    }

    static void verify(const std::string& provider) {
        CppConsumer(Roster::find(provider), provider).verify();
        CppStampConsumer(Roster::findStamps(provider), provider).verify();
        CppModelConsumer(Roster::findModels(provider), provider).verify();
        CppObjectConsumer(Roster::findObjects(provider), provider).verify();
        CppFlowConsumer(Roster::findFlows(provider), provider).verify();
        CppBufferConsumer(Roster::findBuffers(provider), provider).verify();
        CppSlotConsumer(Roster::findSlots(provider), provider).verify();
        CppTravelConsumer(Roster::findTravels(provider), provider).verify();
    }

    static void attach() {
        polyglue_token scope{};
        expect(attachment().scope(nullptr, scope));
        const auto clerk = polyglue::detail::Object<Clerk>::host(std::make_shared<CppClerk>(9), scope);
        expect(static_cast<polyglue::Status>(polyglue_service_set(polyglue::detail::Object<Clerk>::key(), clerk.token(), nullptr)));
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
