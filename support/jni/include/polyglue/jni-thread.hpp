#ifndef POLYGLUE_JNI_THREAD_HPP
#define POLYGLUE_JNI_THREAD_HPP

#include <jni.h>

namespace polyglue::jni {

class Thread {
   public:
    explicit Thread(JavaVM* vm) noexcept : vm_(vm) {
        void* environment = nullptr;
        const auto status = vm_->GetEnv(&environment, JNI_VERSION_1_6);

        if (status == JNI_OK) {
            environment_ = static_cast<JNIEnv*>(environment);
        }

        if (status == JNI_EDETACHED) {
#if defined(__ANDROID__)
            const auto attached = vm_->AttachCurrentThread(&environment_, nullptr);
#else
            const auto attached = vm_->AttachCurrentThread(&environment, nullptr);
            environment_ = static_cast<JNIEnv*>(environment);
#endif
            attached_ = attached == JNI_OK;

            if (!attached_) {
                environment_ = nullptr;
            }
        }
    }

    Thread(const Thread&) = delete;
    Thread& operator=(const Thread&) = delete;

    ~Thread() {
        if (attached_) {
            vm_->DetachCurrentThread();
        }
    }

    JNIEnv* environment() const noexcept {
        return environment_;
    }

   private:
    JavaVM* vm_;
    JNIEnv* environment_ = nullptr;
    bool attached_ = false;
};

}  // namespace polyglue::jni

#endif
