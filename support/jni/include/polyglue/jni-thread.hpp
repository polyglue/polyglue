#ifndef POLYGLUE_JNI_THREAD_HPP
#define POLYGLUE_JNI_THREAD_HPP

#include <jni.h>

namespace polyglue::jni {

class Thread {
   public:
    explicit Thread(JavaVM* vm) noexcept : stored_vm(vm) {
        void* environment = nullptr;
        const auto status = stored_vm->GetEnv(&environment, JNI_VERSION_1_6);

        if (status == JNI_OK) {
            stored_environment = static_cast<JNIEnv*>(environment);
        }

        if (status == JNI_EDETACHED) {
#if defined(__ANDROID__)
            const auto attached = stored_vm->AttachCurrentThread(&stored_environment, nullptr);
#else
            const auto attached = stored_vm->AttachCurrentThread(&environment, nullptr);
            stored_environment = static_cast<JNIEnv*>(environment);
#endif
            stored_attached = attached == JNI_OK;

            if (!stored_attached) {
                stored_environment = nullptr;
            }
        }
    }

    Thread(const Thread&) = delete;
    Thread& operator=(const Thread&) = delete;

    ~Thread() {
        if (stored_attached) {
            stored_vm->DetachCurrentThread();
        }
    }

    JNIEnv* environment() const noexcept {
        return stored_environment;
    }

   private:
    JavaVM* stored_vm;
    JNIEnv* stored_environment = nullptr;
    bool stored_attached = false;
};

}  // namespace polyglue::jni

#endif
