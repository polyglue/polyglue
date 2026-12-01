#ifndef POLYGLUE_JNI_STREAM_SIGNAL_HPP
#define POLYGLUE_JNI_STREAM_SIGNAL_HPP

#include <jni.h>
#include <polyglue/notification.h>
#include <polyglue/stream.h>

#include <new>
#include <polyglue/jni-global-references.hpp>
#include <polyglue/jni-thread.hpp>
#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

// Wakes the Kotlin collector of a stream when its subscription has an event, by calling signal() on a Kotlin object that the notification keeps alive.
class StreamSignal {
   public:
    static polyglue_status watch(JNIEnv* env, polyglue_token subscription, jobject target) noexcept {
        JavaVM* vm = nullptr;

        if (target == nullptr || env->GetJavaVM(&vm) != JNI_OK) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto type = env->GetObjectClass(target);

        if (type == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto method = env->GetMethodID(type, "signal", "()V");
        env->DeleteLocalRef(type);

        if (method == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_INCOMPATIBLE_CONTRACT;
        }

        const auto root = GlobalReferences::create(env, target);

        if (root == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        auto* signal = new (std::nothrow) StreamSignal(vm, root, method);

        if (signal == nullptr) {
            GlobalReferences::release(env, root);
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        polyglue_notification notification{signal, notify, destroy};
        const auto status = polyglue_stream_watch(subscription, &notification);

        if (status != POLYGLUE_OK) {
            GlobalReferences::release(env, root);
            delete signal;
        }

        return status;
    }

   private:
    StreamSignal(JavaVM* vm, jobject root, jmethodID method) noexcept : storedVm(vm), storedRoot(root), storedMethod(method) {}

    static void POLYGLUE_CALL notify(void* cookie) noexcept {
        auto* signal = static_cast<StreamSignal*>(cookie);
        const Thread thread(signal->storedVm);
        auto* env = thread.environment();

        if (env == nullptr) {
            return;
        }

        env->CallVoidMethod(signal->storedRoot, signal->storedMethod);

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
    }

    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        auto* signal = static_cast<StreamSignal*>(cookie);
        const Thread thread(signal->storedVm);
        auto* env = thread.environment();

        if (env != nullptr) {
            GlobalReferences::release(env, signal->storedRoot);
        }

        delete signal;
    }

    JavaVM* storedVm;
    jobject storedRoot;
    jmethodID storedMethod;
};

}  // namespace polyglue::jni

#endif
