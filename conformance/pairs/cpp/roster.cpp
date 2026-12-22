#include <fstream>
#include <stdexcept>

#include "cpp-consumer.hpp"
#include "cpp-partner.hpp"
#include "cpp-stamp-consumer.hpp"
#include "cpp-stamp-partner.hpp"
#include "native-c.hpp"
#include "pairs.hpp"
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

void Roster::joinNative() {
    join("cpp", std::make_shared<CppPartner>());
    joinStamps("cpp", std::make_shared<CppStampPartner>());
    NativeC::join(c_host_partner, pairs_roster_join);
    NativeC::join(c_host_stamp_partner, pairs_roster_join_stamps);
}

void Roster::verifyNative(std::string provider) {
    if (provider != "cpp") {
        CppConsumer(find(provider), provider).verify();
        CppStampConsumer(findStamps(provider), provider).verify();
    }

    if (provider != "c") {
        NativeC::verify(provider, pairs_roster_find, c_host_verify);
        NativeC::verify(provider, pairs_roster_find_stamps, c_host_verify_stamps);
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
