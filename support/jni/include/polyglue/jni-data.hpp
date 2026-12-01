#ifndef POLYGLUE_JNI_DATA_HPP
#define POLYGLUE_JNI_DATA_HPP

#include <jni.h>
#include <polyglue/data.h>

#include <cstdint>
#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

// A JVM ByteArray lives on a movable heap, so it enters native storage only through one explicit copy, and leaves it the same way.
class Data {
   public:
    static polyglue_status publish(JNIEnv* env, jlongArray output, polyglue_token owner) noexcept {
        if (Values::writeToken(env, output, owner)) {
            return POLYGLUE_OK;
        }

        polyglue_data_release(owner);
        return POLYGLUE_INVALID_ARGUMENT;
    }

    // The JVM may hand out a copy of the array elements. Only the runtime admission is counted as a PolyGlue copy, and the elements are released without writing back.
    static polyglue_status copy(JNIEnv* env, polyglue_token context, jbyteArray bytes, polyglue_token& owner) noexcept {
        const auto length = env->GetArrayLength(bytes);
        jbyte* elements = env->GetByteArrayElements(bytes, nullptr);

        if (elements == nullptr) {
            env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        const polyglue_bytes_view view{reinterpret_cast<const std::uint8_t*>(elements), static_cast<std::uint64_t>(length)};
        const auto status = polyglue_data_copy(context, view, &owner);
        env->ReleaseByteArrayElements(bytes, elements, JNI_ABORT);
        return status;
    }

    static polyglue_status read(JNIEnv* env, polyglue_token owner, jobjectArray output) noexcept {
        Target target{env, output};
        const auto status = polyglue_data_read(owner, Data::fill, &target);
        return status == POLYGLUE_OK ? target.status : status;
    }

   private:
    struct Target {
        JNIEnv* env;
        jobjectArray output;
        polyglue_status status = POLYGLUE_OK;
    };

    static polyglue_status POLYGLUE_CALL fill(void* cookie, polyglue_bytes_view view) {
        auto& target = *static_cast<Target*>(cookie);

        if (view.size > static_cast<std::uint64_t>(INT32_MAX)) {
            target.status = POLYGLUE_RESOURCE_EXHAUSTED;
            return POLYGLUE_OK;
        }

        const auto length = static_cast<jsize>(view.size);
        const auto array = target.env->NewByteArray(length);

        if (array == nullptr) {
            target.env->ExceptionClear();
            target.status = POLYGLUE_RESOURCE_EXHAUSTED;
            return POLYGLUE_OK;
        }

        target.env->SetByteArrayRegion(array, 0, length, reinterpret_cast<const jbyte*>(view.data));
        target.env->SetObjectArrayElement(target.output, 0, array);
        target.env->DeleteLocalRef(array);
        target.status = target.env->ExceptionCheck() ? POLYGLUE_INVALID_ARGUMENT : POLYGLUE_OK;
        return POLYGLUE_OK;
    }
};

}  // namespace polyglue::jni

#endif
