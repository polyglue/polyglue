#ifndef POLYGLUE_JNI_ENVIRONMENT_HPP
#define POLYGLUE_JNI_ENVIRONMENT_HPP

#include <jni.h>

#include <polyglue/jni/local.hpp>
#include <polyglue/limits.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

namespace polyglue::jni {

// One call between C++ and the JVM: the JNI functions of its thread and what the call converted so far.
class Environment {
   public:
    explicit Environment(JNIEnv* env) noexcept : storedEnvironment(env) {}
    Environment(const Environment&) = delete;
    Environment& operator=(const Environment&) = delete;

    JNIEnv* operator->() const noexcept { return storedEnvironment; }
    JNIEnv* get() const noexcept { return storedEnvironment; }

    // Throws the pending exception of the JVM as a failure.
    void check() const {
        if (storedEnvironment->ExceptionCheck() == JNI_TRUE) {
            throw taken();
        }
    }

    // Owns a reference that a JNI function returned, whose exception is thrown here.
    template <typename T>
    Local<T> own(T reference) const {
        Local<T> local(storedEnvironment, reference);
        check();
        return local;
    }

    // Owns a reference that a JNI function creates, which is null only without memory.
    template <typename T>
    Local<T> created(T reference) const {
        auto local = own(reference);

        if (!local) {
            throw RuntimeError(Status::ResourceExhausted);
        }

        return local;
    }

    // Java and Kotlin code can hold null where the IDL has no optional.
    static void require(jobject value) {
        if (value == nullptr) {
            refuse("A value that is not optional is null");
        }
    }

    [[noreturn]] static void refuse(const char* message);

    detail::Limits limits;

   private:
    // Clears the pending exception and describes it.
    RuntimeError taken() const noexcept;

    JNIEnv* storedEnvironment;
};

}  // namespace polyglue::jni

#endif
