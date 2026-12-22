#include <array>
#include <fstream>
#include <stdexcept>

#include "../c/c-host.h"
#include "cpp-consumer.hpp"
#include "cpp-partner.hpp"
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

void Roster::joinNative() {
    join("cpp", std::make_shared<CppPartner>());
    polyglue_token partner{};
    const auto created = c_host_partner(&partner);

    if (created != polyglue::Status::Ok) {
        throw std::runtime_error("C could not create its partner");
    }

    const auto joined = pairs_roster_join(polyglue_error_text("c"), partner, nullptr);
    polyglue_provider_release(partner, nullptr);

    if (joined != polyglue::Status::Ok) {
        throw std::runtime_error("The partner of C could not join");
    }
}

void Roster::verifyNative(std::string provider) {
    if (provider != "cpp") {
        CppConsumer(find(provider), provider).verify();
    }

    if (provider == "c") {
        return;
    }

    polyglue_token partner{};
    std::array<char, 256> message{};
    auto status = pairs_roster_find(polyglue_error_text(provider.c_str()), &partner, nullptr);

    if (status == polyglue::Status::Ok) {
        status = c_host_verify(partner, provider.c_str(), message.data(), message.size());
        polyglue_provider_release(partner, nullptr);
    }

    if (status != polyglue::Status::Ok) {
        throw std::runtime_error(message.data());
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
