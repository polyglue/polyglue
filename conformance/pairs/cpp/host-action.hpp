#ifndef CONFORMANCE_PAIRS_HOST_ACTION_HPP
#define CONFORMANCE_PAIRS_HOST_ACTION_HPP

#include <exception>
#include <string>
#include <utility>

#include "cpp-host.hpp"
#include "csharp-runtime.hpp"
#include "jvm-runtime.hpp"
#include "native-c.hpp"
#include "pairs.hpp"
#include "python-runtime.hpp"

#ifdef __APPLE__
#include "native-objc.hpp"
#include "swift-runtime.hpp"
#endif

namespace conformance::pairs {

// One action of a host, such as join, verify, attach, detach, meet or miss, and the caller that waits for its answer.
class HostAction {
   public:
    HostAction(std::string host, std::string action, std::string other, polyglue::Completion<bool> completion) : storedHost(std::move(host)), storedAction(std::move(action)), storedOther(std::move(other)), storedCompletion(std::move(completion)) {}

    void run() const noexcept {
        try {
            storedCompletion.complete(answer());
        } catch (const std::exception& error) {
            storedCompletion.fail(polyglue::Status::ProviderFailed, error.what());
        }
    }

   private:
    bool answer() const {
        if (storedHost == "c") {
            return NativeC::run(storedAction, storedOther);
        }

        if (storedHost == "cpp") {
            return CppHost::run(storedAction, storedOther);
        }

        if (storedHost == "python") {
            return PythonRuntime::run(storedAction, storedOther);
        }

        if (storedHost == "csharp") {
            return CsharpRuntime::run(storedAction, storedOther);
        }

#ifdef __APPLE__
        if (storedHost == "objc") {
            return NativeObjc::run(storedAction, storedOther);
        }

        if (storedHost == "swift") {
            return SwiftRuntime::run(storedAction, storedOther);
        }
#endif

        return JvmRuntime::run(storedHost, storedAction, storedOther);
    }

    std::string storedHost;
    std::string storedAction;
    std::string storedOther;
    polyglue::Completion<bool> storedCompletion;
};

}  // namespace conformance::pairs

#endif
