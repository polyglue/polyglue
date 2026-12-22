#ifndef CONFORMANCE_PAIRS_CPP_SLOT_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_SLOT_CONSUMER_HPP

#include <atomic>
#include <chrono>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <thread>
#include <utility>

#include "cpp-recorder.hpp"
#include "pairs.hpp"

namespace conformance::pairs {

// Reaches the clerk of a partner through its slot from C++ and records each passed case.
class CppSlotConsumer {
   public:
    CppSlotConsumer(std::shared_ptr<SlotPartner> partner, std::string provider) : storedPartner(std::move(partner)), storedProvider(provider), storedRecorder(std::move(provider)) {}

    void verify() const {
        polyglue::ServiceRegistry::clear<Clerk>();
        const auto clerk = polyglue::ServiceRegistry::get<Clerk>();
        require(isEmpty(*clerk), "missing-service");
        std::atomic<int> signals = 0;
        auto observation = polyglue::ServiceRegistry::observe<Clerk>([&signals] { ++signals; });
        const bool set = signaled(signals, [this] { storedPartner->setClerk(1); });
        require(holds(*clerk, 1), "set");
        const bool notified = signaled(signals, [this] { storedPartner->notifyClerk(); });
        storedPartner->setClerk(2);
        require(holds(*clerk, 2), "replace");
        observation.close();
        const int count = signals;
        storedPartner->clearClerk();
        require(set && notified && signals == count, "observe");
        require(isEmpty(*clerk), "clear");
    }

    static bool isEmpty(Clerk& clerk) {
        return !polyglue::ServiceRegistry::contains<Clerk>() && CppRecorder::failure([&clerk] { clerk.name(); }) == polyglue::Status::MissingService;
    }

   private:
    bool holds(Clerk& clerk, int number) const { return polyglue::ServiceRegistry::contains<Clerk>() && clerk.name() == storedProvider + ":" + std::to_string(number); }

    template <typename Change>
    static bool signaled(const std::atomic<int>& signals, const Change& change) {
        const int count = signals;
        change();

        for (int patience = 10000; patience > 0 && signals == count; --patience) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return signals > count;
    }

    void require(bool condition, const std::string& name) const { storedRecorder.require(condition, "services.slot." + name, "input-output"); }

    std::shared_ptr<SlotPartner> storedPartner;
    std::string storedProvider;
    CppRecorder storedRecorder;
};

}  // namespace conformance::pairs

#endif
