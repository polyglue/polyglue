#ifndef POLYGLUE_JNI_THREAD_HPP
#define POLYGLUE_JNI_THREAD_HPP

#include <jni.h>

namespace polyglue::jni {

// Gives a native thread its JNI functions. A thread the JVM does not know is attached until the scope ends.
class Thread {
   public:
    Thread() noexcept;
    ~Thread();
    Thread(const Thread&) = delete;
    Thread& operator=(const Thread&) = delete;

    // Null when the JVM refuses the thread, such as while it ends.
    JNIEnv* environment() const noexcept { return storedEnvironment; }

    // The functions of a thread the JVM must serve.
    JNIEnv* require() const;

   private:
    JNIEnv* storedEnvironment = nullptr;
    bool storedAttached = false;
};

}  // namespace polyglue::jni

#endif
