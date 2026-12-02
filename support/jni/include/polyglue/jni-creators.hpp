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
        Declaration(polyglue_service_key key, std::uint32_t language, const char* implementation, const char* binding) noexcept;
    };

    static jint load(JavaVM* vm, JNIEnv* env) noexcept;

   private:
    struct Entry {
        std::string identity;
        std::string implementation;
        std::string binding;
        std::uint32_t language = 0;
        jclass type = nullptr;
        jmethodID create = nullptr;
    };

    static polyglue_status POLYGLUE_CALL createImplementation(void* host, polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details);
    static polyglue_status fail(polyglue_status status, const std::string& identity, const std::string& message, polyglue_error_details** details) noexcept;
    static std::string describe(JNIEnv* env, jthrowable error);

    static std::mutex& mutex() noexcept;
    static std::vector<Entry>& entries() noexcept;
};

}  // namespace polyglue::jni

#endif
