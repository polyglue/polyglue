#ifndef POLYGLUE_JNI_PROVIDER_HPP
#define POLYGLUE_JNI_PROVIDER_HPP

#include <atomic>
#include <bit>
#include <new>
#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/jni-errors.hpp>
#include <polyglue/jni-global-references.hpp>
#include <polyglue/jni-thread.hpp>
#include <polyglue/jni-values.hpp>
#include <string_view>

namespace polyglue::jni {

class Provider {
   public:
    static polyglue_status create(JNIEnv* env, jobject callback, Provider*& result) noexcept {
        JavaVM* vm = nullptr;

        if (callback == nullptr || env->GetJavaVM(&vm) != JNI_OK) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto type = env->GetObjectClass(callback);

        if (type == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto invoke = env->GetMethodID(type, "invoke", "(I[J[[B[J[[B[J[J[[B)I");
        env->DeleteLocalRef(type);

        if (invoke == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto root = GlobalReferences::create(env, callback);

        if (root == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        result = new (std::nothrow) Provider(vm, root, invoke);

        if (result == nullptr) {
            GlobalReferences::release(env, root);
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        return POLYGLUE_OK;
    }

    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        auto* provider = static_cast<Provider*>(cookie);
        const Thread thread(provider->storedVm);
        auto* env = thread.environment();

        if (env == nullptr) {
            defer(provider);
            return;
        }

        dispose(env, provider);
    }

    static polyglue_status drain(JNIEnv* env) noexcept {
        JavaVM* vm = nullptr;

        if (env->GetJavaVM(&vm) != JNI_OK) {
            return POLYGLUE_INVALID_STATE;
        }

        auto* pending = deferred.exchange(nullptr, std::memory_order_acquire);

        while (pending != nullptr) {
            auto* provider = pending;
            pending = provider->storedNext;

            if (provider->storedVm == vm) {
                dispose(env, provider);
            } else {
                defer(provider);
            }
        }

        return POLYGLUE_OK;
    }

    template <std::size_t Input, std::size_t Output, typename SendBytes, typename ReceiveBytes>
    polyglue_status call(jint operation, std::array<jlong, Input>& input, std::array<jlong, Output>& output, jsize inputWidth, jsize outputWidth, SendBytes send, ReceiveBytes receive, const polyglue_token* completion = nullptr, const polyglue_token* execution = nullptr, polyglue_error_details** details = nullptr, std::string_view operationName = {}) const noexcept {
        const Thread thread(storedVm);
        auto* env = thread.environment();

        if (env == nullptr || env->ExceptionCheck()) {
            return POLYGLUE_PROVIDER_FAILED;
        }

        if (env->PushLocalFrame(8) != JNI_OK) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto status = invoke(env, operation, input, output, inputWidth, outputWidth, send, receive, completion, execution, details, operationName);
        env->PopLocalFrame(nullptr);
        return status;
    }

   private:
    Provider(JavaVM* vm, jobject callback, jmethodID invoke) noexcept : storedVm(vm), storedCallback(callback), storedInvoke(invoke) {}

    static void defer(Provider* provider) noexcept {
        auto* first = deferred.load(std::memory_order_relaxed);

        do {
            provider->storedNext = first;
        } while (!deferred.compare_exchange_weak(first, provider, std::memory_order_release, std::memory_order_relaxed));
    }

    static void dispose(JNIEnv* env, Provider* provider) noexcept {
        GlobalReferences::release(env, provider->storedCallback);
        delete provider;
    }

    template <std::size_t Input, std::size_t Output, typename SendBytes, typename ReceiveBytes>
    polyglue_status invoke(JNIEnv* env, jint operation, std::array<jlong, Input>& input, std::array<jlong, Output>& output, jsize inputWidth, jsize outputWidth, SendBytes send, ReceiveBytes receive, const polyglue_token* completion, const polyglue_token* execution, polyglue_error_details** details, std::string_view operationName) const noexcept {
        const auto arguments = env->NewLongArray(static_cast<jsize>(Input));

        if (arguments == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto result = env->NewLongArray(static_cast<jsize>(Output));

        if (result == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto inputBytes = ByteArrays::create(env, inputWidth);

        if (inputWidth != 0 && inputBytes == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto outputBytes = ByteArrays::create(env, outputWidth);

        if (outputWidth != 0 && outputBytes == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        ByteArrays inputArrays(env, inputBytes);
        const auto sent = send(input, inputArrays);

        if (sent != POLYGLUE_OK) {
            return sent;
        }

        if (!Values::write(env, arguments, input)) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        jlongArray completionWords = nullptr;
        jlongArray executionWords = nullptr;

        if (completion != nullptr && execution != nullptr) {
            completionWords = env->NewLongArray(4);

            if (completionWords != nullptr) {
                executionWords = env->NewLongArray(4);
            }

            if (executionWords == nullptr || !Values::writeToken(env, completionWords, *completion) || !Values::writeToken(env, executionWords, *execution)) {
                env->ExceptionClear();
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }
        }

        const auto failure = ByteArrays::create(env, Errors::slots);

        if (failure == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto status = std::bit_cast<polyglue_status>(env->CallIntMethod(storedCallback, storedInvoke, operation, arguments, inputBytes, result, outputBytes, completionWords, executionWords, failure));

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return POLYGLUE_PROVIDER_FAILED;
        }

        if (status != POLYGLUE_OK) {
            Errors::publish(env, failure, status, details, operationName);
            return status;
        }

        if (completionWords != nullptr) {
            return status;
        }

        if (!Values::read(env, result, output)) {
            env->ExceptionClear();
            return POLYGLUE_PROVIDER_FAILED;
        }

        ByteArrays outputArrays(env, outputBytes);
        return receive(outputArrays);
    }

    JavaVM* storedVm;
    jobject storedCallback;
    jmethodID storedInvoke;
    Provider* storedNext = nullptr;
    inline static std::atomic<Provider*> deferred{nullptr};
};

}  // namespace polyglue::jni

#endif
