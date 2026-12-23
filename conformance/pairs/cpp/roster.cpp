#include <fstream>
#include <stdexcept>

#include "cpp-buffer-consumer.hpp"
#include "cpp-buffer-partner.hpp"
#include "cpp-consumer.hpp"
#include "cpp-flow-consumer.hpp"
#include "cpp-flow-partner.hpp"
#include "cpp-host.hpp"
#include "cpp-model-consumer.hpp"
#include "cpp-model-partner.hpp"
#include "cpp-object-consumer.hpp"
#include "cpp-object-partner.hpp"
#include "cpp-partner.hpp"
#include "cpp-slot-consumer.hpp"
#include "cpp-slot-partner.hpp"
#include "cpp-stamp-consumer.hpp"
#include "cpp-stamp-partner.hpp"
#include "cpp-tracked-data.hpp"
#include "cpp-travel-consumer.hpp"
#include "cpp-travel-partner.hpp"
#include "csharp-runtime.hpp"
#include "native-c.hpp"
#include "pairs.hpp"
#include "python-runtime.hpp"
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

void Roster::joinPython() {
    PythonRuntime::start();
    PythonRuntime::expect("join", "python");
}

void Roster::verifyPython(std::string provider) {
    PythonRuntime::expect("verify", provider);
}

void Roster::joinCsharp() {
    CsharpRuntime::start();
    CsharpRuntime::expect("join", "csharp");
}

void Roster::verifyCsharp(std::string provider) {
    CsharpRuntime::expect("verify", provider);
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

void Roster::attach(std::string host) {
    if (host == "c") {
        NativeC::expect(c_host_attach(), "C could not attach");
    } else if (host == "python") {
        PythonRuntime::expect("attach", host);
    } else if (host == "csharp") {
        CsharpRuntime::expect("attach", host);
    } else {
        CppHost::attach();
    }
}

bool Roster::detach(std::string host) {
    if (host == "python") {
        return PythonRuntime::call("detach", host);
    }

    if (host == "csharp") {
        return CsharpRuntime::call("detach", host);
    }

    if (host == "c") {
        NativeC::expect(c_host_detach(), "C could not detach");
    } else {
        CppHost::detach();
    }

    return true;
}

void Roster::meetClerk(std::string provider) {
    if (provider != "cpp") {
        CppHost::meet(provider);
    }

    if (provider != "c") {
        NativeC::meet(provider);
    }

    if (provider != "python") {
        PythonRuntime::expect("meet", provider);
    }

    if (provider != "csharp") {
        CsharpRuntime::expect("meet", provider);
    }
}

void Roster::missClerk(std::string provider) {
    if (provider != "cpp") {
        CppHost::miss(provider);
    }

    if (provider != "c") {
        NativeC::miss(provider);
    }

    if (provider != "python") {
        PythonRuntime::expect("miss", provider);
    }

    if (provider != "csharp") {
        CsharpRuntime::expect("miss", provider);
    }
}

void Roster::leave(std::string host) {
    RosterBook::shared().leave(host);
}

void Roster::joinNative() {
    join("cpp", std::make_shared<CppPartner>());
    joinStamps("cpp", std::make_shared<CppStampPartner>());
    joinModels("cpp", std::make_shared<CppModelPartner>());
    joinObjects("cpp", std::make_shared<CppObjectPartner>());
    joinFlows("cpp", FlowPartner::wrap(std::make_shared<CppFlowPartner>()));
    joinBuffers("cpp", BufferPartner::wrap(std::make_shared<CppBufferPartner>()));
    joinSlots("cpp", std::make_shared<CppSlotPartner>());
    joinTravels("cpp", TravelPartner::wrap(std::make_shared<CppTravelPartner>()));
    NativeC::join(c_host_partner, pairs_roster_join);
    NativeC::join(c_host_stamp_partner, pairs_roster_join_stamps);
    NativeC::join(c_host_model_partner, pairs_roster_join_models);
    NativeC::join(c_host_object_partner, pairs_roster_join_objects);
    NativeC::join(c_host_flow_partner, pairs_roster_join_flows);
    NativeC::join(c_host_buffer_partner, pairs_roster_join_buffers);
    NativeC::join(c_host_slot_partner, pairs_roster_join_slots);
    NativeC::join(c_host_travel_partner, pairs_roster_join_travels);
}

void Roster::verifyNative(std::string provider) {
    if (provider != "cpp") {
        CppConsumer(find(provider), provider).verify();
        CppStampConsumer(findStamps(provider), provider).verify();
        CppModelConsumer(findModels(provider), provider).verify();
        CppObjectConsumer(findObjects(provider), provider).verify();
        CppFlowConsumer(findFlows(provider), provider).verify();
        CppBufferConsumer(findBuffers(provider), provider).verify();
        CppSlotConsumer(findSlots(provider), provider).verify();
        CppTravelConsumer(findTravels(provider), provider).verify();
    }

    if (provider != "c") {
        NativeC::verify(provider, pairs_roster_find, c_host_verify);
        NativeC::verify(provider, pairs_roster_find_stamps, c_host_verify_stamps);
        NativeC::verify(provider, pairs_roster_find_models, c_host_verify_models);
        NativeC::verify(provider, pairs_roster_find_objects, c_host_verify_objects);
        NativeC::verify(provider, pairs_roster_find_flows, c_host_verify_flows);
        NativeC::verify(provider, pairs_roster_find_buffers, c_host_verify_buffers);
        NativeC::verify(provider, pairs_roster_find_slots, c_host_verify_slots);
        NativeC::verify(provider, pairs_roster_find_travels, c_host_verify_travels);
    }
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
