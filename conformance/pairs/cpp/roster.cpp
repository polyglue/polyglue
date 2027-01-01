#include <fstream>
#include <pairs/BufferPartner.hpp>
#include <pairs/FlowPartner.hpp>
#include <pairs/ModelPartner.hpp>
#include <pairs/ObjectPartner.hpp>
#include <pairs/Partner.hpp>
#include <pairs/Roster.hpp>
#include <pairs/SlotPartner.hpp>
#include <pairs/StampPartner.hpp>
#include <pairs/TravelPartner.hpp>
#include <stdexcept>

#include "cpp-tracked-data.hpp"
#include "host-runner.hpp"
#include "roster-book.hpp"

namespace conformance::pairs {

void Roster::join(std::string host, std::shared_ptr<Partner> partner) {
    RosterBook::shared().join(host, std::move(partner));
}

std::shared_ptr<Partner> Roster::find(std::string host) {
    return RosterBook::shared().find(host);
}

void Roster::passed(std::string caseId, std::string usage, std::string consumer, std::string provider) {
    RosterBook::shared().passed(caseId + " " + usage + " " + consumer + " " + provider);
}

void Roster::joinStamps(std::string host, std::shared_ptr<StampPartner> partner) {
    RosterBook::shared().joinStamps(host, std::move(partner));
}

std::shared_ptr<StampPartner> Roster::findStamps(std::string host) {
    return RosterBook::shared().findStamps(host);
}

void Roster::joinModels(std::string host, std::shared_ptr<ModelPartner> partner) {
    RosterBook::shared().joinModels(host, std::move(partner));
}

std::shared_ptr<ModelPartner> Roster::findModels(std::string host) {
    return RosterBook::shared().findModels(host);
}

void Roster::joinObjects(std::string host, std::shared_ptr<ObjectPartner> partner) {
    RosterBook::shared().joinObjects(host, std::move(partner));
}

std::shared_ptr<ObjectPartner> Roster::findObjects(std::string host) {
    return RosterBook::shared().findObjects(host);
}

void Roster::joinFlows(std::string host, std::shared_ptr<FlowPartner> partner) {
    RosterBook::shared().joinFlows(host, std::move(partner));
}

std::shared_ptr<FlowPartner> Roster::findFlows(std::string host) {
    return RosterBook::shared().findFlows(host);
}

void Roster::joinBuffers(std::string host, std::shared_ptr<BufferPartner> partner) {
    RosterBook::shared().joinBuffers(host, std::move(partner));
}

std::shared_ptr<BufferPartner> Roster::findBuffers(std::string host) {
    return RosterBook::shared().findBuffers(host);
}

void Roster::joinSlots(std::string host, std::shared_ptr<SlotPartner> partner) {
    RosterBook::shared().joinSlots(host, std::move(partner));
}

std::shared_ptr<SlotPartner> Roster::findSlots(std::string host) {
    return RosterBook::shared().findSlots(host);
}

void Roster::joinTravels(std::string host, std::shared_ptr<TravelPartner> partner) {
    RosterBook::shared().joinTravels(host, std::move(partner));
}

std::shared_ptr<TravelPartner> Roster::findTravels(std::string host) {
    return RosterBook::shared().findTravels(host);
}

polyglue::DataRef Roster::trackedData() {
    return CppTrackedData::create();
}

int32_t Roster::freedCount() {
    return CppTrackedData::freed();
}

void Roster::leave(std::string host) {
    RosterBook::shared().leave(host);
}

void Roster::run(std::string host, std::string action, std::string other, polyglue::Completion<bool> completion) {
    HostRunner::shared().post(HostAction(std::move(host), std::move(action), std::move(other), std::move(completion)));
}

void Roster::save(std::string path) {
    std::ofstream file(path, std::ios::binary);

    for (const auto& line : RosterBook::shared().lines()) {
        file << line << "\n";
    }

    if (!file.flush()) {
        throw std::runtime_error("The passed cases could not be written");
    }
}

}  // namespace conformance::pairs
