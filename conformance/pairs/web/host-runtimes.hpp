#ifndef CONFORMANCE_PAIRS_HOST_RUNTIMES_HPP
#define CONFORMANCE_PAIRS_HOST_RUNTIMES_HPP

#include <stdexcept>
#include <string>

#include "cpp-host.hpp"
#include "native-c.hpp"

namespace conformance::pairs {

// Finds the runtime of a host in WebAssembly, which holds C and C++. The page runs its other hosts itself.
class HostRuntimes {
   public:
    static bool run(const std::string& host, const std::string& action, const std::string& other) {
        if (host == "c") {
            return NativeC::run(action, other);
        }

        if (host == "cpp") {
            return CppHost::run(action, other);
        }

        throw std::invalid_argument("WebAssembly has no host " + host);
    }
};

}  // namespace conformance::pairs

#endif
