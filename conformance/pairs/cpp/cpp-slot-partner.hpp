#ifndef CONFORMANCE_PAIRS_CPP_SLOT_PARTNER_HPP
#define CONFORMANCE_PAIRS_CPP_SLOT_PARTNER_HPP

#include <cstdint>
#include <memory>
#include <polyglue/service-registry.hpp>

#include "cpp-clerk.hpp"
#include "pairs.hpp"

namespace conformance::pairs {

// The partner that C++ implements for the service slot of Clerk.
class CppSlotPartner final : public SlotPartner {
   public:
    void setClerk(std::int32_t number) override { polyglue::ServiceRegistry::set<Clerk>(std::make_shared<CppClerk>(number)); }

    void clearClerk() override { polyglue::ServiceRegistry::clear<Clerk>(); }

    void notifyClerk() override { polyglue::ServiceRegistry::notify<Clerk>(); }
};

}  // namespace conformance::pairs

#endif
