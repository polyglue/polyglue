#ifndef POLYGLUE_JNI_ASYNC_CONSUMER_HPP
#define POLYGLUE_JNI_ASYNC_CONSUMER_HPP

#include <array>
#include <atomic>
#include <cstddef>
#include <polyglue/async.h>
#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

class AsyncConsumer {
   public:
    using Deliver = polyglue_status (*)(AsyncConsumer&, JNIEnv*, polyglue_token) noexcept;

    static polyglue_status create(JNIEnv* env, jobject consumer, Deliver deliver, AsyncConsumer*& result) noexcept;
    static polyglue_status drain(JNIEnv* env) noexcept;
    static void discard(JNIEnv* env, AsyncConsumer* consumer) noexcept;
    static polyglue_status watch(JNIEnv* env, AsyncConsumer* consumer, polyglue_token operation) noexcept;

    template <std::size_t Width, typename Copy>
    polyglue_status materialize(JNIEnv* env, const std::array<jlong, Width>& words, jsize byte_slots, Copy copy) noexcept {
        const auto values = env->NewLongArray(static_cast<jsize>(Width));

        if (values == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto bytes = ByteArrays::create(env, byte_slots);
        polyglue_status status = POLYGLUE_RESOURCE_EXHAUSTED;

        if (byte_slots == 0 || bytes != nullptr) {
            ByteArrays output(env, bytes);
            status = copy(output);

            if (status == POLYGLUE_OK) {
                if (write(env, values, words)) {
                    status = static_cast<polyglue_status>(env->CallIntMethod(stored_root, stored_materialize, values, bytes));
                } else {
                    status = POLYGLUE_RESOURCE_EXHAUSTED;
                }
            }
        }

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            status = POLYGLUE_RESOURCE_EXHAUSTED;
        }

        env->DeleteLocalRef(bytes);
        env->DeleteLocalRef(values);
        return status;
    }

   private:
    AsyncConsumer(JavaVM* vm, jobject root, jmethodID materialize, jmethodID complete, Deliver deliver) noexcept;

    static void POLYGLUE_CALL notify(void* cookie) noexcept;
    static void POLYGLUE_CALL destroy(void* cookie) noexcept;
    static void defer(AsyncConsumer* consumer) noexcept;
    void finish(JNIEnv* env) noexcept;

    JavaVM* stored_vm;
    jobject stored_root;
    jmethodID stored_materialize;
    jmethodID stored_complete;
    Deliver stored_deliver;
    polyglue_token stored_operation{};
    bool notified = false;
    AsyncConsumer* stored_next = nullptr;
    inline static std::atomic<AsyncConsumer*> deferred{nullptr};
};

}  // namespace polyglue::jni

#endif
