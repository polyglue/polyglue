#ifndef POLYGLUE_JNI_SIGNAL_HPP
#define POLYGLUE_JNI_SIGNAL_HPP

#include <jni.h>
#include <polyglue/notification.h>

#include <functional>
#include <polyglue/jni/environment.hpp>

namespace polyglue::jni {

// Runs a Runnable of the JVM when native code has news, such as an item of a stream or a caller that cancels.
class Signal {
   public:
    // The function of the runtime that takes the notification.
    using Watch = abi::Status(POLYGLUE_CALL*)(abi::Token, abi::Notification*, abi::ErrorDetails**);

    Signal() = delete;

    static std::function<void()> function(const Environment& env, jobject runnable);
    static void watch(const Environment& env, abi::Token ticket, jobject runnable, Watch watch);

   private:
    static void POLYGLUE_CALL notify(void* data) noexcept;
    static void POLYGLUE_CALL forget(void* data) noexcept;
};

}  // namespace polyglue::jni

#endif
