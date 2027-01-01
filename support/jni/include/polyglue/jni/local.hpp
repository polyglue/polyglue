#ifndef POLYGLUE_JNI_LOCAL_HPP
#define POLYGLUE_JNI_LOCAL_HPP

#include <jni.h>

#include <utility>

namespace polyglue::jni {

// Owns one local reference. A loop over a list gives each one back at once, because older versions of Android keep only 512.
template <typename T = jobject>
class Local {
   public:
    Local() noexcept = default;
    Local(JNIEnv* env, jobject reference) noexcept : storedEnvironment(env), storedReference(static_cast<T>(reference)) {}
    Local(Local&& other) noexcept : storedEnvironment(other.storedEnvironment), storedReference(other.release()) {}

    template <typename Other>
    Local(Local<Other>&& other) noexcept : Local(other.environment(), other.release()) {}

    Local& operator=(Local&& other) noexcept {
        std::swap(storedEnvironment, other.storedEnvironment);
        std::swap(storedReference, other.storedReference);
        return *this;
    }

    ~Local() {
        if (storedReference != nullptr) {
            storedEnvironment->DeleteLocalRef(storedReference);
        }
    }

    explicit operator bool() const noexcept { return storedReference != nullptr; }
    T get() const noexcept { return storedReference; }
    T release() noexcept { return std::exchange(storedReference, nullptr); }
    JNIEnv* environment() const noexcept { return storedEnvironment; }

   private:
    JNIEnv* storedEnvironment = nullptr;
    T storedReference = nullptr;
};

}  // namespace polyglue::jni

#endif
