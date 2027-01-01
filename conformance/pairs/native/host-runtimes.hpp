#ifndef CONFORMANCE_PAIRS_HOST_RUNTIMES_HPP
#define CONFORMANCE_PAIRS_HOST_RUNTIMES_HPP

#include <stdexcept>
#include <string>
#include <vector>

#include "cpp-host.hpp"
#include "native-c.hpp"

#ifdef __ANDROID__
#include "art-runtime.hpp"
#endif

#ifdef PAIRS_JVM
#include "jvm-runtime.hpp"
#endif

#ifdef PAIRS_PYTHON
#include "python-runtime.hpp"
#endif

#ifdef PAIRS_HOSTFXR
#include "csharp-runtime.hpp"
#endif

#ifdef PAIRS_OBJC
#include "native-objc.hpp"
#endif

#ifdef PAIRS_SWIFT
#include "swift-runtime.hpp"
#endif

namespace conformance::pairs {

// Finds the runtime of a host in a native process. The build names the hosts of the app binary.
class HostRuntimes {
   public:
    static std::vector<std::string> hosts() {
        std::vector<std::string> names{"c", "cpp"};
#ifdef PAIRS_OBJC
        names.emplace_back("objc");
#endif
#ifdef PAIRS_SWIFT
        names.emplace_back("swift");
#endif
#ifdef PAIRS_PYTHON
        names.emplace_back("python");
#endif
#ifdef PAIRS_HOSTFXR
        names.emplace_back("csharp");
#endif
#ifdef PAIRS_JVM
        names.emplace_back("java");
        names.emplace_back("kotlin");
#endif
        return names;
    }

    static bool run(const std::string& host, const std::string& action, const std::string& other) {
        if (host == "c") {
            return NativeC::run(action, other);
        }

        if (host == "cpp") {
            return CppHost::run(action, other);
        }

#ifdef PAIRS_OBJC
        if (host == "objc") {
            return NativeObjc::run(action, other);
        }
#endif

#ifdef PAIRS_SWIFT
        if (host == "swift") {
            return SwiftRuntime::run(action, other);
        }
#endif

#ifdef PAIRS_PYTHON
        if (host == "python") {
            return PythonRuntime::run(action, other);
        }
#endif

#ifdef PAIRS_HOSTFXR
        if (host == "csharp") {
            return CsharpRuntime::run(action, other);
        }
#endif

        if (host == "java" || host == "kotlin") {
#ifdef PAIRS_JVM
            return JvmRuntime::run(host, action, other);
#elif defined(__ANDROID__)
            return ArtRuntime::run(host, action, other);
#endif
        }

        throw std::invalid_argument("The app binary has no host " + host);
    }
};

}  // namespace conformance::pairs

#endif
