#ifndef POLYGLUE_JNI_SERVICE_OBSERVER_HPP
#define POLYGLUE_JNI_SERVICE_OBSERVER_HPP

#include <jni.h>
#include <polyglue/notification.h>

#include <new>
#include <polyglue/jni-global-references.hpp>
#include <polyglue/jni-thread.hpp>

namespace polyglue::jni {

// Forwards the change signals of a service slot to a Kotlin observer on whatever thread changed the slot.
class ServiceObserver {
   public:
    static Status create(JNIEnv* env, jobject observer, abi::Notification& notification) noexcept {
        JavaVM* vm = nullptr;

        if (observer == nullptr || env->GetJavaVM(&vm) != JNI_OK) {
            return Status::InvalidArgument;
        }

        const auto type = env->GetObjectClass(observer);

        if (type == nullptr) {
            return Status::InvalidArgument;
        }

        const auto signal = env->GetMethodID(type, "signal", "()V");
        env->DeleteLocalRef(type);

        if (signal == nullptr) {
            env->ExceptionClear();
            return Status::InvalidArgument;
        }

        const auto root = GlobalReferences::create(env, observer);

        if (root == nullptr) {
            return Status::ResourceExhausted;
        }

        auto* created = new (std::nothrow) ServiceObserver(vm, root, signal);

        if (created == nullptr) {
            GlobalReferences::release(env, root);
            return Status::ResourceExhausted;
        }

        notification = {created, dispatch, destroy};
        return Status::Ok;
    }

    // Releases an observer the runtime never accepted.
    static void discard(abi::Notification& notification) noexcept { destroy(notification.data); }

   private:
    ServiceObserver(JavaVM* vm, jobject root, jmethodID signal) noexcept : storedVm(vm), storedRoot(root), storedSignal(signal) {}

    // A Kotlin observer that throws loses that signal only, and the exception never crosses the C ABI.
    static void POLYGLUE_CALL dispatch(void* data) noexcept {
        auto* observer = static_cast<ServiceObserver*>(data);
        const Thread thread(observer->storedVm);
        auto* env = thread.environment();

        if (env == nullptr) {
            return;
        }

        env->CallVoidMethod(observer->storedRoot, observer->storedSignal);

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        auto* observer = static_cast<ServiceObserver*>(data);
        const Thread thread(observer->storedVm);
        auto* env = thread.environment();

        if (env != nullptr) {
            GlobalReferences::release(env, observer->storedRoot);
        }

        delete observer;
    }

    JavaVM* storedVm;
    jobject storedRoot;
    jmethodID storedSignal;
};

}  // namespace polyglue::jni

#endif
