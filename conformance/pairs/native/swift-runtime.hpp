#ifndef CONFORMANCE_PAIRS_SWIFT_RUNTIME_HPP
#define CONFORMANCE_PAIRS_SWIFT_RUNTIME_HPP

#include <polyglue/bootstrap.h>

#include <cstdint>
#include <stdexcept>
#include <string>

#include "host-library.hpp"

namespace conformance::pairs {

// Runs the Swift host, a library with no PolyGlue core of its own. It borrows the core of the app binary, so Swift shares one runtime with the other hosts.
class SwiftRuntime {
   public:
    // Calls one action of the Swift host with the name of a host and returns whether it is done. The first call opens the library, and Swift prints a failure.
    static bool run(const std::string& action, const std::string& other) {
        static const Call call = start();
        const auto result = call(action.c_str(), other.c_str());

        if (result < 0) {
            throw std::runtime_error("The Swift host failed in " + action + " with " + other);
        }

        return result == 1;
    }

   private:
    using Call = std::int32_t (*)(const char* action, const char* other);

    static Call start() {
        const HostLibrary library(PAIRS_FOLDER "/libPairsHost.dylib");
        const polyglue::abi::BootstrapTable* table = nullptr;

        if (polyglue_bootstrap(polyglue::abi::abiVersion, &table) != polyglue::Status::Ok || library.find<decltype(&polyglue_borrow)>("polyglue_borrow")(table) != polyglue::Status::Ok) {
            throw std::runtime_error("The Swift host could not borrow the core of the app binary");
        }

        return library.find<Call>("pairs_swift_run");
    }
};

}  // namespace conformance::pairs

#endif
