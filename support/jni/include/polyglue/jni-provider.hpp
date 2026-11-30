#ifndef POLYGLUE_JNI_PROVIDER_HPP
#define POLYGLUE_JNI_PROVIDER_HPP

#include <atomic>
#include <bit>
#include <new>
#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/jni-thread.hpp>
#include <polyglue/jni-values.hpp>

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

        const auto invoke = env->GetMethodID(type, "invoke", "(I[J[[B[J[[B[J[J)I");
        env->DeleteLocalRef(type);

        if (invoke == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto root = env->NewGlobalRef(callback);

        if (root == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        result = new (std::nothrow) Provider(vm, root, invoke);

        if (result == nullptr) {
            env->DeleteGlobalRef(root);
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        return POLYGLUE_OK;
    }

    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        auto* provider = static_cast<Provider*>(cookie);
        const Thread thread(provider->stored_vm);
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
            pending = provider->stored_next;

            if (provider->stored_vm == vm) {
                dispose(env, provider);
            } else {
                defer(provider);
            }
        }

        return POLYGLUE_OK;
    }

    template <std::size_t Input, std::size_t Output, typename SendBytes, typename ReceiveBytes>
    polyglue_status call(jint operation, std::array<jlong, Input>& input, std::array<jlong, Output>& output, jsize input_width, jsize output_width, SendBytes send, ReceiveBytes receive, const polyglue_token* completion = nullptr, const polyglue_token* execution = nullptr) const noexcept {
        const Thread thread(stored_vm);
        auto* env = thread.environment();

        if (env == nullptr || env->ExceptionCheck()) {
            return POLYGLUE_PROVIDER_FAILED;
        }

        if (env->PushLocalFrame(8) != JNI_OK) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto status = invoke(env, operation, input, output, input_width, output_width, send, receive, completion, execution);
        env->PopLocalFrame(nullptr);
        return status;
    }

   private:
    Provider(JavaVM* vm, jobject callback, jmethodID invoke) noexcept : stored_vm(vm), stored_callback(callback), stored_invoke(invoke) {}

    static void defer(Provider* provider) noexcept {
        auto* first = deferred.load(std::memory_order_relaxed);

        do {
            provider->stored_next = first;
        } while (!deferred.compare_exchange_weak(first, provider, std::memory_order_release, std::memory_order_relaxed));
    }

    static void dispose(JNIEnv* env, Provider* provider) noexcept {
        env->DeleteGlobalRef(provider->stored_callback);
        delete provider;
    }

    template <std::size_t Input, std::size_t Output, typename SendBytes, typename ReceiveBytes>
    polyglue_status invoke(JNIEnv* env, jint operation, std::array<jlong, Input>& input, std::array<jlong, Output>& output, jsize input_width, jsize output_width, SendBytes send, ReceiveBytes receive, const polyglue_token* completion, const polyglue_token* execution) const noexcept {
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

        const auto input_bytes = ByteArrays::create(env, input_width);

        if (input_width != 0 && input_bytes == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto output_bytes = ByteArrays::create(env, output_width);

        if (output_width != 0 && output_bytes == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        ByteArrays input_arrays(env, input_bytes);
        const auto sent = send(input, input_arrays);

        if (sent != POLYGLUE_OK) {
            return sent;
        }

        if (!write(env, arguments, input)) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        jlongArray completion_words = nullptr;
        jlongArray execution_words = nullptr;

        if (completion != nullptr && execution != nullptr) {
            completion_words = env->NewLongArray(4);

            if (completion_words != nullptr) {
                execution_words = env->NewLongArray(4);
            }

            if (execution_words == nullptr || !write_token(env, completion_words, *completion) || !write_token(env, execution_words, *execution)) {
                env->ExceptionClear();
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }
        }

        const auto status = std::bit_cast<polyglue_status>(env->CallIntMethod(stored_callback, stored_invoke, operation, arguments, input_bytes, result, output_bytes, completion_words, execution_words));

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return POLYGLUE_PROVIDER_FAILED;
        }

        if (status != POLYGLUE_OK || completion_words != nullptr) {
            return status;
        }

        if (!read(env, result, output)) {
            env->ExceptionClear();
            return POLYGLUE_PROVIDER_FAILED;
        }

        ByteArrays output_arrays(env, output_bytes);
        return receive(output_arrays);
    }

    JavaVM* stored_vm;
    jobject stored_callback;
    jmethodID stored_invoke;
    Provider* stored_next = nullptr;
    inline static std::atomic<Provider*> deferred{nullptr};
};

}  // namespace polyglue::jni

#endif
