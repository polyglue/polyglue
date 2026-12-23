#ifndef POLYGLUE_JNI_CREATORS_HPP
#define POLYGLUE_JNI_CREATORS_HPP

#include <jni.h>
#include <polyglue/service.h>

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace polyglue::jni {

// Creates the Kotlin and Java implementations the IDL names. The generated glue declares each one while the app binary loads, JNI_OnLoad finds their binding classes while the app's class loader is current, and the first call through an empty service slot calls the binding's createImplementation on the calling thread.
class Creators {
   public:
    // One generated declaration, constructed while the app binary loads.
    class Declaration {
       public:
        Declaration(abi::ServiceKey key, std::uint32_t language, const char* implementation, const char* binding) noexcept;
    };

    static jint load(JavaVM* vm, JNIEnv* env) noexcept;

   private:
    struct Entry {
        std::string identity;
        std::string implementation;
        std::string binding;
        std::uint32_t language = 0;
        abi::ServiceKey key{};
        // Weak, because a global reference to a class keeps its class loader loaded forever. The loader keeps the class as long as the app can run.
        jweak type = nullptr;
        jmethodID create = nullptr;
    };

    static abi::Status POLYGLUE_CALL createImplementation(void* host, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details);
    static Status fail(Status status, const std::string& identity, const std::string& message, abi::ErrorDetails** details) noexcept;
    static std::string describe(JNIEnv* env, jthrowable error);
    static jobject callObject(JNIEnv* env, jobject target, const char* name, const char* signature, jstring argument) noexcept;

    static std::mutex& mutex() noexcept;
    static std::vector<Entry>& entries() noexcept;
};

}  // namespace polyglue::jni

#endif
