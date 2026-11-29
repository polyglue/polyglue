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
    static pg_status create(JNIEnv* env, jobject callback, Provider*& result) noexcept {
        JavaVM* vm = nullptr;

        if (callback == nullptr || env->GetJavaVM(&vm) != JNI_OK) {
            return PG_INVALID_ARGUMENT;
        }

        const auto type = env->GetObjectClass(callback);

        if (type == nullptr) {
            return PG_INVALID_ARGUMENT;
        }

        const auto invoke = env->GetMethodID(type, "invoke", "(I[J[[B[J[[B[J[J)I");
        env->DeleteLocalRef(type);

        if (invoke == nullptr) {
            return PG_INVALID_ARGUMENT;
        }

        const auto root = env->NewGlobalRef(callback);

        if (root == nullptr) {
            return PG_RESOURCE_EXHAUSTED;
        }

        result = new (std::nothrow) Provider(vm, root, invoke);

        if (result == nullptr) {
            env->DeleteGlobalRef(root);
            return PG_RESOURCE_EXHAUSTED;
        }

        return PG_OK;
    }

    static void PG_CALL destroy(void* cookie) noexcept {
        auto* provider = static_cast<Provider*>(cookie);
        const Thread thread(provider->vm_);
        auto* env = thread.environment();

        if (env == nullptr) {
            defer(provider);
            return;
        }

        dispose(env, provider);
    }

    static pg_status drain(JNIEnv* env) noexcept {
        JavaVM* vm = nullptr;

        if (env->GetJavaVM(&vm) != JNI_OK) {
            return PG_INVALID_STATE;
        }

        auto* pending = deferred_.exchange(nullptr, std::memory_order_acquire);

        while (pending != nullptr) {
            auto* provider = pending;
            pending = provider->next_;

            if (provider->vm_ == vm) {
                dispose(env, provider);
            } else {
                defer(provider);
            }
        }

        return PG_OK;
    }

    template <std::size_t Input, std::size_t Output>
    pg_status call(jint operation, const std::array<jlong, Input>& input, std::array<jlong, Output>& output) const noexcept {
        const auto no_bytes = [](ByteArrays&) noexcept -> pg_status { return PG_OK; };
        return call(operation, input, output, 0, 0, no_bytes, no_bytes);
    }

    template <std::size_t Input, std::size_t Output, typename SendBytes, typename ReceiveBytes>
    pg_status call(jint operation, const std::array<jlong, Input>& input, std::array<jlong, Output>& output, jsize input_width, jsize output_width, SendBytes send, ReceiveBytes receive, const pg_token* completion = nullptr, const pg_token* execution = nullptr) const noexcept {
        const Thread thread(vm_);
        auto* env = thread.environment();

        if (env == nullptr || env->ExceptionCheck()) {
            return PG_PROVIDER_FAILED;
        }

        if (env->PushLocalFrame(8) != JNI_OK) {
            env->ExceptionClear();
            return PG_RESOURCE_EXHAUSTED;
        }

        const auto status = invoke(env, operation, input, output, input_width, output_width, send, receive, completion, execution);
        env->PopLocalFrame(nullptr);
        return status;
    }

   private:
    Provider(JavaVM* vm, jobject callback, jmethodID invoke) noexcept : vm_(vm), callback_(callback), invoke_(invoke) {}

    static void defer(Provider* provider) noexcept {
        auto* first = deferred_.load(std::memory_order_relaxed);

        do {
            provider->next_ = first;
        } while (!deferred_.compare_exchange_weak(first, provider, std::memory_order_release, std::memory_order_relaxed));
    }

    static void dispose(JNIEnv* env, Provider* provider) noexcept {
        env->DeleteGlobalRef(provider->callback_);
        delete provider;
    }

    template <std::size_t Input, std::size_t Output, typename SendBytes, typename ReceiveBytes>
    pg_status invoke(JNIEnv* env, jint operation, const std::array<jlong, Input>& input, std::array<jlong, Output>& output, jsize input_width, jsize output_width, SendBytes send, ReceiveBytes receive, const pg_token* completion, const pg_token* execution) const noexcept {
        const auto arguments = env->NewLongArray(static_cast<jsize>(Input));

        if (arguments == nullptr || !write(env, arguments, input)) {
            env->ExceptionClear();
            return PG_RESOURCE_EXHAUSTED;
        }

        const auto result = env->NewLongArray(static_cast<jsize>(Output));

        if (result == nullptr) {
            env->ExceptionClear();
            return PG_RESOURCE_EXHAUSTED;
        }

        const auto input_bytes = ByteArrays::create(env, input_width);

        if (input_width != 0 && input_bytes == nullptr) {
            env->ExceptionClear();
            return PG_RESOURCE_EXHAUSTED;
        }

        const auto output_bytes = ByteArrays::create(env, output_width);

        if (output_width != 0 && output_bytes == nullptr) {
            env->ExceptionClear();
            return PG_RESOURCE_EXHAUSTED;
        }

        ByteArrays input_arrays(env, input_bytes);
        const auto sent = send(input_arrays);

        if (sent != PG_OK) {
            return sent;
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
                return PG_RESOURCE_EXHAUSTED;
            }
        }

        const auto status = std::bit_cast<pg_status>(env->CallIntMethod(callback_, invoke_, operation, arguments, input_bytes, result, output_bytes, completion_words, execution_words));

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return PG_PROVIDER_FAILED;
        }

        if (status != PG_OK || completion_words != nullptr) {
            return status;
        }

        if (!read(env, result, output)) {
            env->ExceptionClear();
            return PG_PROVIDER_FAILED;
        }

        ByteArrays output_arrays(env, output_bytes);
        return receive(output_arrays);
    }

    JavaVM* vm_;
    jobject callback_;
    jmethodID invoke_;
    Provider* next_ = nullptr;
    inline static std::atomic<Provider*> deferred_{nullptr};
};

}  // namespace polyglue::jni

#endif
