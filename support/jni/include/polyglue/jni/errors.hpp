#ifndef POLYGLUE_JNI_ERRORS_HPP
#define POLYGLUE_JNI_ERRORS_HPP

#include <jni.h>

#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/local.hpp>
#include <polyglue/runtime-error.hpp>

namespace polyglue::jni {

// Moves failures between C++ and the PolyGlueRuntimeError of the JVM.
class Errors {
   public:
    Errors() = delete;

    // Reads the failure of an implementation, which keeps the status and the details of a PolyGlueRuntimeError.
    static RuntimeError read(const Environment& env, jthrowable error);

    static Local<jthrowable> write(const Environment& env, const RuntimeError& error);

    // Throws a failure in the JVM once the native function returns.
    static void raise(JNIEnv* env, const RuntimeError& error) noexcept;

    // Reads a status the JVM names. A code that no status has means that the implementation failed.
    static Status status(jint code) noexcept;
};

}  // namespace polyglue::jni

#endif
