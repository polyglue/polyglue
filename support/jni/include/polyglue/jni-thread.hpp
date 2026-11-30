#ifndef POLYGLUE_JNI_THREAD_HPP
#define POLYGLUE_JNI_THREAD_HPP

#include <jni.h>

namespace polyglue::jni {

class Thread {
   public:
    explicit Thread(JavaVM* vm) noexcept : storedVm(vm) {
        void* environment = nullptr;
        const auto status = storedVm->GetEnv(&environment, JNI_VERSION_1_6);

        if (status == JNI_OK) {
            storedEnvironment = static_cast<JNIEnv*>(environment);
        }

        if (status == JNI_EDETACHED) {
#if defined(__ANDROID__)
            const auto attached = storedVm->AttachCurrentThread(&storedEnvironment, nullptr);
#else
            const auto attached = storedVm->AttachCurrentThread(&environment, nullptr);
            storedEnvironment = static_cast<JNIEnv*>(environment);
#endif
            storedAttached = attached == JNI_OK;

            if (!storedAttached) {
                storedEnvironment = nullptr;
            }
        }
    }

    Thread(const Thread&) = delete;
    Thread& operator=(const Thread&) = delete;

    ~Thread() {
        if (storedAttached) {
            storedVm->DetachCurrentThread();
        }
    }

    JNIEnv* environment() const noexcept {
        return storedEnvironment;
    }

   private:
    JavaVM* storedVm;
    JNIEnv* storedEnvironment = nullptr;
    bool storedAttached = false;
};

}  // namespace polyglue::jni

#endif
