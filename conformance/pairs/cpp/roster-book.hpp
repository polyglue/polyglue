#ifndef CONFORMANCE_PAIRS_ROSTER_BOOK_HPP
#define CONFORMANCE_PAIRS_ROSTER_BOOK_HPP

#include <map>
#include <memory>
#include <mutex>
#include <pairs/BufferPartner.hpp>
#include <pairs/FlowPartner.hpp>
#include <pairs/ModelPartner.hpp>
#include <pairs/ObjectPartner.hpp>
#include <pairs/Partner.hpp>
#include <pairs/SlotPartner.hpp>
#include <pairs/StampPartner.hpp>
#include <pairs/TravelPartner.hpp>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

namespace conformance::pairs {

// The partners and the passed cases of this process.
class RosterBook {
   public:
    static RosterBook& shared() {
        static RosterBook book;
        return book;
    }

    void join(const std::string& host, std::shared_ptr<Partner> partner) {
        const std::lock_guard lock(storedMutex);
        storedPartners[host] = std::move(partner);
    }

    std::shared_ptr<Partner> find(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        return storedPartners.at(host);
    }

    void joinStamps(const std::string& host, std::shared_ptr<StampPartner> partner) {
        const std::lock_guard lock(storedMutex);
        storedStampPartners[host] = std::move(partner);
    }

    std::shared_ptr<StampPartner> findStamps(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        return storedStampPartners.at(host);
    }

    void joinModels(const std::string& host, std::shared_ptr<ModelPartner> partner) {
        const std::lock_guard lock(storedMutex);
        storedModelPartners[host] = std::move(partner);
    }

    std::shared_ptr<ModelPartner> findModels(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        return storedModelPartners.at(host);
    }

    void joinObjects(const std::string& host, std::shared_ptr<ObjectPartner> partner) {
        const std::lock_guard lock(storedMutex);
        storedObjectPartners[host] = std::move(partner);
    }

    std::shared_ptr<ObjectPartner> findObjects(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        return storedObjectPartners.at(host);
    }

    void joinFlows(const std::string& host, std::shared_ptr<FlowPartner> partner) {
        const std::lock_guard lock(storedMutex);
        storedFlowPartners[host] = std::move(partner);
    }

    std::shared_ptr<FlowPartner> findFlows(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        return storedFlowPartners.at(host);
    }

    void joinBuffers(const std::string& host, std::shared_ptr<BufferPartner> partner) {
        const std::lock_guard lock(storedMutex);
        storedBufferPartners[host] = std::move(partner);
    }

    std::shared_ptr<BufferPartner> findBuffers(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        return storedBufferPartners.at(host);
    }

    void joinSlots(const std::string& host, std::shared_ptr<SlotPartner> partner) {
        const std::lock_guard lock(storedMutex);
        storedSlotPartners[host] = std::move(partner);
    }

    std::shared_ptr<SlotPartner> findSlots(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        return storedSlotPartners.at(host);
    }

    void joinTravels(const std::string& host, std::shared_ptr<TravelPartner> partner) {
        const std::lock_guard lock(storedMutex);
        storedTravelPartners[host] = std::move(partner);
    }

    std::shared_ptr<TravelPartner> findTravels(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        return storedTravelPartners.at(host);
    }

    void leave(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        storedPartners.erase(host);
        storedStampPartners.erase(host);
        storedModelPartners.erase(host);
        storedObjectPartners.erase(host);
        storedFlowPartners.erase(host);
        storedBufferPartners.erase(host);
        storedSlotPartners.erase(host);
        storedTravelPartners.erase(host);
    }

    // A case passes once per pair, so a second report means that a consumer ran twice.
    void passed(const std::string& line) {
        const std::lock_guard lock(storedMutex);

        if (!storedLines.insert(line).second) {
            throw std::logic_error("The case was already recorded: " + line);
        }
    }

    std::set<std::string> lines() {
        const std::lock_guard lock(storedMutex);
        return storedLines;
    }

   private:
    RosterBook() = default;

    std::mutex storedMutex;
    std::map<std::string, std::shared_ptr<Partner>> storedPartners;
    std::map<std::string, std::shared_ptr<StampPartner>> storedStampPartners;
    std::map<std::string, std::shared_ptr<ModelPartner>> storedModelPartners;
    std::map<std::string, std::shared_ptr<ObjectPartner>> storedObjectPartners;
    std::map<std::string, std::shared_ptr<FlowPartner>> storedFlowPartners;
    std::map<std::string, std::shared_ptr<BufferPartner>> storedBufferPartners;
    std::map<std::string, std::shared_ptr<SlotPartner>> storedSlotPartners;
    std::map<std::string, std::shared_ptr<TravelPartner>> storedTravelPartners;
    std::set<std::string> storedLines;
};

}  // namespace conformance::pairs

#endif
