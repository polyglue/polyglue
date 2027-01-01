#ifndef POLYGLUE_JNI_MACHINE_HPP
#define POLYGLUE_JNI_MACHINE_HPP

#include <jni.h>
#include <polyglue/abi.h>

#include <cstdint>
#include <polyglue/host-attachment.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/local.hpp>
#include <polyglue/status.hpp>
#include <string>

namespace polyglue::jni {

// The JVM that loaded the app binary, with its attachment in the process runtime, which Java and Kotlin share.
class Machine {
   public:
    Machine() = delete;

    // Returns the JNI version the support needs, or JNI_ERR.
    static jint load(JavaVM* vm) noexcept;

    static JavaVM* vm() noexcept { return storedVm; }

    // Finds a class of the app from any thread, by its name with slashes.
    static Local<jclass> find(const Environment& env, const std::string& name);

    // The first use opens the attachment. A closed one refuses new objects.
    static abi::Token attachment();
    static Status close(std::uint64_t timeoutMilliseconds) noexcept;

    // Keeps a ticket for the JVM, so a call through it fails once the JVM closed.
    static void hold(abi::Token ticket);

   private:
    static std::uint8_t POLYGLUE_CALL isCurrent(void* vm) noexcept;
    static detail::HostAttachment& host() noexcept;

    static inline JavaVM* storedVm = nullptr;
    // Weak, because a strong reference would keep the class loader and the app binary loaded forever.
    static inline jweak storedLoader = nullptr;
    static inline jmethodID storedLoadClass = nullptr;
};

}  // namespace polyglue::jni

#endif
