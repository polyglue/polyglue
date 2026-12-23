#ifndef CONFORMANCE_PAIRS_ART_RUNTIME_HPP
#define CONFORMANCE_PAIRS_ART_RUNTIME_HPP

#include <jni.h>

#include <polyglue/jni-thread.hpp>
#include <string>

#include "jvm-call.hpp"

namespace conformance::pairs {

// Runs Java and Kotlin on the runtime of an Android app, which already runs before the first host.
class ArtRuntime {
   public:
    // Keeps JvmHost for the life of the process. The app hands it over, because a native thread cannot find a class of the app.
    static void connect(JNIEnv* environment, jclass type) {
        JvmCall::require(environment->GetJavaVM(&machine) == JNI_OK, "be found");
        hostType = static_cast<jclass>(environment->NewGlobalRef(type));
    }

    static bool run(const std::string& host, const std::string& action, const std::string& other) {
        JvmCall::require(hostType != nullptr, "run before the app connects it");
        const polyglue::jni::Thread thread(machine);
        auto* environment = thread.environment();
        JvmCall::require(environment != nullptr, "attach the thread of the hosts");
        return JvmCall::run(environment, hostType, host, action, other);
    }

   private:
    inline static JavaVM* machine = nullptr;
    inline static jclass hostType = nullptr;
};

}  // namespace conformance::pairs

#endif
