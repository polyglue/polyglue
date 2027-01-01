#ifndef CONFORMANCE_PAIRS_PAIRS_RUN_HPP
#define CONFORMANCE_PAIRS_PAIRS_RUN_HPP

#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>

#include "host-runtimes.hpp"

namespace conformance::pairs {

// Runs every ordered pair of the hosts of an app binary without Dart, in the order that the Dart run uses.
class PairsRun {
   public:
    static void verify() {
        for (const auto& host : HostRuntimes::hosts()) {
            expect(host, "join", host);
        }

        for (const auto& provider : HostRuntimes::hosts()) {
            expectAll("verify", provider);
        }

        for (const auto& host : HostRuntimes::hosts()) {
            Roster::leave(host);
        }

        for (const auto& provider : HostRuntimes::hosts()) {
            verifyDetach(provider);
        }
    }

   private:
    // Detaches a host while its clerk is in the slot.
    static void verifyDetach(const std::string& provider) {
        expect(provider, "attach", provider);
        expectAll("meet", provider);
        detach(provider);
        expectAll("miss", provider);
    }

    // A host leaves the process runtime once the threads and the collectors of the other hosts released its objects.
    static void detach(const std::string& host) {
        for (int attempt = 0; attempt < 100; ++attempt) {
            collect();

            if (HostRuntimes::run(host, "detach", host)) {
                return;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        throw std::runtime_error("Another host still holds an object of " + host);
    }

    static void collect() {
        for (const auto& host : HostRuntimes::hosts()) {
            if (host == "java" || host == "python" || host == "csharp") {
                expect(host, "collect", host);
            }
        }
    }

    static void expectAll(const std::string& action, const std::string& provider) {
        for (const auto& host : HostRuntimes::hosts()) {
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
