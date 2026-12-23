#ifndef CONFORMANCE_PAIRS_NATIVE_OBJC_HPP
#define CONFORMANCE_PAIRS_NATIVE_OBJC_HPP

#include <cstdint>
#include <stdexcept>
#include <string>

// The entry of objc-host.m, whose header needs Objective-C.
extern "C" std::int32_t objc_host_run(const char* action, const char* other);

namespace conformance::pairs {

// Runs the Objective-C host, which compiles into the app binary.
class NativeObjc {
   public:
    // Calls one action of the Objective-C host with the name of a host and returns whether it is done. Objective-C prints a failure.
    static bool run(const std::string& action, const std::string& other) {
        const auto result = objc_host_run(action.c_str(), other.c_str());

        if (result < 0) {
            throw std::runtime_error("The Objective-C host failed in " + action + " with " + other);
        }

        return result == 1;
    }
};

}  // namespace conformance::pairs

#endif
