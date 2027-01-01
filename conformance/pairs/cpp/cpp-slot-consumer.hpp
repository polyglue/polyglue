#ifndef CONFORMANCE_PAIRS_CPP_SLOT_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_SLOT_CONSUMER_HPP

#include <memory>
#include <pairs/Clerk.hpp>
#include <pairs/SlotPartner.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

#include "cpp-recorder.hpp"

namespace conformance::pairs {

// Reaches the clerk of a partner through its slot from C++ and records each passed case.
class CppSlotConsumer {
   public:
    CppSlotConsumer(std::shared_ptr<SlotPartner> partner, std::string provider) : storedPartner(std::move(partner)), storedProvider(provider), storedRecorder(std::move(provider)) {}

    void verify() const {
        polyglue::ServiceRegistry::clear<Clerk>();
        const auto clerk = polyglue::ServiceRegistry::get<Clerk>();
        require(isEmpty(*clerk), "missing-service");
        storedPartner->setClerk(1);
        require(holds(*clerk, 1), "set");
        storedPartner->setClerk(2);
        require(holds(*clerk, 2), "replace");
        storedPartner->clearClerk();
        require(isEmpty(*clerk), "clear");
    }

    static bool isEmpty(Clerk& clerk) {
        return !polyglue::ServiceRegistry::contains<Clerk>() && CppRecorder::failure([&clerk] { clerk.name(); }) == polyglue::Status::MissingService;
    }

   private:
    bool holds(Clerk& clerk, int number) const { return polyglue::ServiceRegistry::contains<Clerk>() && clerk.name() == storedProvider + ":" + std::to_string(number); }

    void require(bool condition, const std::string& name) const { storedRecorder.require(condition, "services.slot." + name, "input-output"); }

    std::shared_ptr<SlotPartner> storedPartner;
    std::string storedProvider;
    CppRecorder storedRecorder;
};

}  // namespace conformance::pairs

#endif
