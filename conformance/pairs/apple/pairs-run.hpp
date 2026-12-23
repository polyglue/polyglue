#ifndef CONFORMANCE_PAIRS_PAIRS_RUN_HPP
#define CONFORMANCE_PAIRS_PAIRS_RUN_HPP

#include <array>
#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>

#include "host-runtimes.hpp"

namespace conformance::pairs {

// Runs every ordered pair of the hosts on the Apple platforms that have no Dart, in the order that the Dart run uses. No host here has a garbage collector.
class PairsRun {
   public:
    static void verify() {
        for (const std::string host : hosts) {
            expect(host, "join", host);
        }

        for (const std::string provider : hosts) {
            expectAll("verify", provider);
        }

        Roster::leave("objc");
        Roster::leave("swift");

        for (const std::string provider : hosts) {
            verifyDetach(provider);
        }
    }

   private:
    static constexpr std::array hosts{"c", "cpp", "objc", "swift"};

    // Detaches a host while its clerk is in the slot.
    static void verifyDetach(const std::string& provider) {
        expect(provider, "attach", provider);
        expectAll("meet", provider);
        detach(provider);
        expectAll("miss", provider);
    }

    // A host leaves the process runtime once the threads of the other hosts released its objects.
    static void detach(const std::string& host) {
        for (int attempt = 0; attempt < 100; ++attempt) {
            if (HostRuntimes::run(host, "detach", host)) {
                return;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        throw std::runtime_error("Another host still holds an object of " + host);
    }

    static void expectAll(const std::string& action, const std::string& provider) {
        for (const std::string host : hosts) {
            if (host != provider) {
                expect(host, action, provider);
            }
        }
    }

    static void expect(const std::string& host, const std::string& action, const std::string& other) {
        if (!HostRuntimes::run(host, action, other)) {
            throw std::runtime_error(host + " did not finish " + action + " with " + other);
        }
    }
};

}  // namespace conformance::pairs

#endif
