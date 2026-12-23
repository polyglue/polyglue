#ifndef POLYGLUE_JNI_SIGNAL_HPP
#define POLYGLUE_JNI_SIGNAL_HPP

#include <jni.h>
#include <polyglue/notification.h>

#include <new>
#include <polyglue/jni-global-references.hpp>
#include <polyglue/jni-thread.hpp>
#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

// Wakes the JVM code that waits for a native event, such as an item of a stream, the demand of its reader or a caller that cancels, by calling signal() on an object that the notification keeps alive.
class Signal {
   public:
    // The runtime function that registers the notification, such as polyglue_stream_watch for a subscription and polyglue_async_execution_watch for a running operation.
    using Watcher = abi::Status(POLYGLUE_CALL*)(abi::Token, abi::Notification*, abi::ErrorDetails**);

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

        auto* signal = new (std::nothrow) Signal(vm, root, method);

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
    Signal(JavaVM* vm, jobject root, jmethodID method) noexcept : storedVm(vm), storedRoot(root), storedMethod(method) {}

    static void POLYGLUE_CALL notify(void* cookie) noexcept {
        auto* signal = static_cast<Signal*>(cookie);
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
        auto* signal = static_cast<Signal*>(cookie);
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
