#ifndef POLYGLUE_JNI_SERVICE_OBSERVER_HPP
#define POLYGLUE_JNI_SERVICE_OBSERVER_HPP

#include <jni.h>
#include <polyglue/notification.h>

#include <new>
#include <polyglue/jni-thread.hpp>

namespace polyglue::jni {

// Forwards the change signals of a service slot to a Kotlin observer on whatever thread changed the slot.
class ServiceObserver {
   public:
    static polyglue_status create(JNIEnv* env, jobject observer, polyglue_notification& notification) noexcept {
        JavaVM* vm = nullptr;

        if (observer == nullptr || env->GetJavaVM(&vm) != JNI_OK) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto type = env->GetObjectClass(observer);

        if (type == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto signal = env->GetMethodID(type, "signal", "()V");
        env->DeleteLocalRef(type);

        if (signal == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto root = env->NewGlobalRef(observer);

        if (root == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        auto* created = new (std::nothrow) ServiceObserver(vm, root, signal);

        if (created == nullptr) {
            env->DeleteGlobalRef(root);
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        notification = {created, dispatch, destroy};
        return POLYGLUE_OK;
    }

    // Releases an observer the runtime never accepted.
    static void discard(polyglue_notification& notification) noexcept { destroy(notification.data); }

   private:
    ServiceObserver(JavaVM* vm, jobject root, jmethodID signal) noexcept : stored_vm(vm), stored_root(root), stored_signal(signal) {}

    // A Kotlin observer that throws loses that signal only, and the exception never crosses the C ABI.
    static void POLYGLUE_CALL dispatch(void* data) noexcept {
        auto* observer = static_cast<ServiceObserver*>(data);
        const Thread thread(observer->stored_vm);
        auto* env = thread.environment();

        if (env == nullptr) {
            return;
        }

        env->CallVoidMethod(observer->stored_root, observer->stored_signal);

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        auto* observer = static_cast<ServiceObserver*>(data);
        const Thread thread(observer->stored_vm);
        auto* env = thread.environment();

        if (env != nullptr) {
            env->DeleteGlobalRef(observer->stored_root);
        }

        delete observer;
    }

    JavaVM* stored_vm;
    jobject stored_root;
    jmethodID stored_signal;
};

}  // namespace polyglue::jni

#endif
