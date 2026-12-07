#ifndef POLYGLUE_JNI_ASYNC_CONSUMER_HPP
#define POLYGLUE_JNI_ASYNC_CONSUMER_HPP

#include <polyglue/async.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

class AsyncConsumer {
   public:
    using Deliver = polyglue_status (*)(AsyncConsumer&, JNIEnv*, polyglue_token, polyglue_error_details**) noexcept;

    static polyglue_status create(JNIEnv* env, jobject consumer, Deliver deliver, AsyncConsumer*& result) noexcept;
    static polyglue_status drain(JNIEnv* env) noexcept;
    static void discard(JNIEnv* env, AsyncConsumer* consumer) noexcept;
    static polyglue_status watch(JNIEnv* env, AsyncConsumer* consumer, polyglue_token operation) noexcept;

    template <std::size_t Width, typename Copy>
    polyglue_status materialize(JNIEnv* env, const std::array<jlong, Width>& words, jsize byteSlots, Copy copy) noexcept {
        const auto values = env->NewLongArray(static_cast<jsize>(Width));

        if (values == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const auto bytes = ByteArrays::create(env, byteSlots);
        polyglue_status status = POLYGLUE_RESOURCE_EXHAUSTED;

        if (byteSlots == 0 || bytes != nullptr) {
            ByteArrays output(env, bytes);
            status = copy(output);

            if (status == POLYGLUE_OK) {
                if (Values::write(env, values, words)) {
                    status = static_cast<polyglue_status>(env->CallIntMethod(storedRoot, storedMaterialize, values, bytes));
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

    JavaVM* storedVm;
    jobject storedRoot;
    jmethodID storedMaterialize;
    jmethodID storedComplete;
    Deliver storedDeliver;
    polyglue_token storedOperation{};
    bool notified = false;
    AsyncConsumer* storedNext = nullptr;
    inline static std::atomic<AsyncConsumer*> deferred{nullptr};
};

}  // namespace polyglue::jni

#endif
