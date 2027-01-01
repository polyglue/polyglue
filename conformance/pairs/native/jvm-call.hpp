#ifndef CONFORMANCE_PAIRS_JVM_CALL_HPP
#define CONFORMANCE_PAIRS_JVM_CALL_HPP

#include <jni.h>

#include <stdexcept>
#include <string>

namespace conformance::pairs {

// The call to JvmHost, which holds the Java and Kotlin hosts of the JVM or of Android.
class JvmCall {
   public:
    static constexpr const char* hostClass = "conformance/pairs/kotlin/JvmHost";

    // Calls one action of Java or Kotlin with the name of a host and returns whether it is done. Java prints a failure.
    static bool run(JNIEnv* environment, jclass type, const std::string& host, const std::string& action, const std::string& other) {
        const auto method = type == nullptr ? nullptr : environment->GetStaticMethodID(type, "run", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Z");
        const bool done = method != nullptr && environment->CallStaticBooleanMethod(type, method, environment->NewStringUTF(host.c_str()), environment->NewStringUTF(action.c_str()), environment->NewStringUTF(other.c_str())) == JNI_TRUE;
        const bool failed = environment->ExceptionCheck() == JNI_TRUE;

        if (failed) {
            environment->ExceptionDescribe();
            environment->ExceptionClear();
        }

        require(!failed, "run " + action + " of " + host + " with " + other);
        return done;
    }

    static void require(bool condition, const std::string& action) {
        if (!condition) {
            throw std::runtime_error("The JVM could not " + action);
        }
    }
};

}  // namespace conformance::pairs

#endif
