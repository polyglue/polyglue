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

// Wakes the Kotlin collector of a stream when its subscription has an event, or the Kotlin producer of a stream when its subscriber has demand, by calling signal() on a Kotlin object that the notification keeps alive.
class StreamSignal {
   public:
    // The stream function that registers the notification: polyglue_stream_watch for a subscription and polyglue_stream_producer_watch for a producer.
    using Watcher = decltype(&polyglue_stream_watch);

    static Status watch(JNIEnv* env, abi::Token ticket, jobject target, Watcher watcher) noexcept {
        JavaVM* vm = nullptr;

        if (target == nullptr || env->GetJavaVM(&vm) != JNI_OK) {
            return Status::InvalidArgument;
        }

        const auto type = env->GetObjectClass(target);

        if (type == nullptr) {
            env->ExceptionClear();
            return Status::ResourceExhausted;
        }

        const auto method = env->GetMethodID(type, "signal", "()V");
        env->DeleteLocalRef(type);

        if (method == nullptr) {
            env->ExceptionClear();
            return Status::IncompatibleContract;
        }

        const auto root = GlobalReferences::create(env, target);

        if (root == nullptr) {
            env->ExceptionClear();
            return Status::ResourceExhausted;
        }

        auto* signal = new (std::nothrow) StreamSignal(vm, root, method);

        if (signal == nullptr) {
            GlobalReferences::release(env, root);
            return Status::ResourceExhausted;
        }

        abi::Notification notification{signal, notify, destroy};
        const auto status = static_cast<Status>(watcher(ticket, &notification, nullptr));

        if (status != Status::Ok) {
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
