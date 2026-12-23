#ifndef CONFORMANCE_PAIRS_HOST_RUNTIMES_HPP
#define CONFORMANCE_PAIRS_HOST_RUNTIMES_HPP

#include <stdexcept>
#include <string>

#include "cpp-host.hpp"
#include "native-c.hpp"

#ifdef __ANDROID__
#include "art-runtime.hpp"
#endif

#ifdef PAIRS_DESKTOP
#include "csharp-runtime.hpp"
#include "jvm-runtime.hpp"
#include "python-runtime.hpp"
#endif

#ifdef __APPLE__
#include "native-objc.hpp"
#include "swift-runtime.hpp"
#endif

namespace conformance::pairs {

// Finds the runtime of a host in a native process. Every platform has its own hosts.
class HostRuntimes {
   public:
    static bool run(const std::string& host, const std::string& action, const std::string& other) {
        if (host == "c") {
            return NativeC::run(action, other);
        }

        if (host == "cpp") {
            return CppHost::run(action, other);
        }

#ifdef __APPLE__
        if (host == "objc") {
            return NativeObjc::run(action, other);
        }

        if (host == "swift") {
            return SwiftRuntime::run(action, other);
        }
#endif

#ifdef PAIRS_DESKTOP
        if (host == "python") {
            return PythonRuntime::run(action, other);
        }

        if (host == "csharp") {
            return CsharpRuntime::run(action, other);
        }

        return JvmRuntime::run(host, action, other);
#elif defined(__ANDROID__)
        return ArtRuntime::run(host, action, other);
#else
        throw std::invalid_argument("The platform has no host " + host);
#endif
    }
};

}  // namespace conformance::pairs

#endif
