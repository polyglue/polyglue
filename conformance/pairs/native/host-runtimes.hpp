#ifndef CONFORMANCE_PAIRS_HOST_RUNTIMES_HPP
#define CONFORMANCE_PAIRS_HOST_RUNTIMES_HPP

#include <string>

#include "cpp-host.hpp"
#include "csharp-runtime.hpp"
#include "jvm-runtime.hpp"
#include "native-c.hpp"
#include "python-runtime.hpp"

#ifdef __APPLE__
#include "native-objc.hpp"
#include "swift-runtime.hpp"
#endif

namespace conformance::pairs {

// Finds the runtime of a host in a native process.
class HostRuntimes {
   public:
    static bool run(const std::string& host, const std::string& action, const std::string& other) {
        if (host == "c") {
            return NativeC::run(action, other);
        }

        if (host == "cpp") {
            return CppHost::run(action, other);
        }

        if (host == "python") {
            return PythonRuntime::run(action, other);
        }

        if (host == "csharp") {
            return CsharpRuntime::run(action, other);
        }

#ifdef __APPLE__
        if (host == "objc") {
            return NativeObjc::run(action, other);
        }

        if (host == "swift") {
            return SwiftRuntime::run(action, other);
        }
#endif

        return JvmRuntime::run(host, action, other);
    }
};

}  // namespace conformance::pairs

#endif
