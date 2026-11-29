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
    using Deliver = pg_status (*)(AsyncConsumer&, JNIEnv*, pg_token) noexcept;

    static pg_status create(JNIEnv* env, jobject consumer, Deliver deliver, AsyncConsumer*& result) noexcept;
    static pg_status drain(JNIEnv* env) noexcept;
    static void discard(JNIEnv* env, AsyncConsumer* consumer) noexcept;
    static pg_status watch(JNIEnv* env, AsyncConsumer* consumer, pg_token operation) noexcept;

    template <std::size_t Width, typename Copy>
    pg_status materialize(JNIEnv* env, const std::array<jlong, Width>& words, jsize byte_slots, Copy copy) noexcept {
        const auto values = env->NewLongArray(static_cast<jsize>(Width));

        if (values == nullptr) {
            env->ExceptionClear();
            return PG_RESOURCE_EXHAUSTED;
        }

        const auto bytes = ByteArrays::create(env, byte_slots);
        pg_status status = PG_RESOURCE_EXHAUSTED;

        if (byte_slots == 0 || bytes != nullptr) {
            ByteArrays output(env, bytes);
            status = copy(output);

            if (status == PG_OK) {
                if (write(env, values, words)) {
                    status = static_cast<pg_status>(env->CallIntMethod(root_, materialize_, values, bytes));
                } else {
                    status = PG_RESOURCE_EXHAUSTED;
                }
            }
        }

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            status = PG_RESOURCE_EXHAUSTED;
        }

        env->DeleteLocalRef(bytes);
        env->DeleteLocalRef(values);
        return status;
    }

   private:
    AsyncConsumer(JavaVM* vm, jobject root, jmethodID materialize, jmethodID complete, Deliver deliver) noexcept;

    static void PG_CALL notify(void* cookie) noexcept;
    static void PG_CALL destroy(void* cookie) noexcept;
    static void defer(AsyncConsumer* consumer) noexcept;
    void finish(JNIEnv* env) noexcept;

    JavaVM* vm_;
    jobject root_;
    jmethodID materialize_;
    jmethodID complete_;
    Deliver deliver_;
    pg_token operation_{};
    bool notified_ = false;
    AsyncConsumer* next_ = nullptr;
    inline static std::atomic<AsyncConsumer*> deferred_{nullptr};
};

}  // namespace polyglue::jni

#endif
