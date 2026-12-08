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
    static Status publish(JNIEnv* env, jlongArray output, abi::Token owner) noexcept {
        if (Values::writeToken(env, output, owner)) {
            return Status::Ok;
        }

        polyglue_data_release(owner);
        return Status::InvalidArgument;
    }

    // The JVM may hand out a copy of the array elements. Only the runtime admission is counted as a PolyGlue copy, and the elements are released without writing back.
    static Status copy(JNIEnv* env, abi::Token context, jbyteArray bytes, abi::Token& owner) noexcept {
        const auto length = env->GetArrayLength(bytes);
        jbyte* elements = env->GetByteArrayElements(bytes, nullptr);

        if (elements == nullptr) {
            env->ExceptionClear();
            return Status::ResourceExhausted;
        }

        const abi::BytesView view{reinterpret_cast<const std::uint8_t*>(elements), static_cast<std::uint64_t>(length)};
        const auto status = static_cast<Status>(polyglue_data_copy(context, view, &owner));
        env->ReleaseByteArrayElements(bytes, elements, JNI_ABORT);
        return status;
    }

    static Status read(JNIEnv* env, abi::Token owner, jobjectArray output) noexcept {
        Target target{env, output};
        const auto status = static_cast<Status>(polyglue_data_read(owner, Data::fill, &target));
        return status == Status::Ok ? target.status : status;
    }

   private:
    struct Target {
        JNIEnv* env;
        jobjectArray output;
        Status status = Status::Ok;
    };

    static abi::Status POLYGLUE_CALL fill(void* cookie, abi::BytesView view) {
        auto& target = *static_cast<Target*>(cookie);

        if (view.size > static_cast<std::uint64_t>(INT32_MAX)) {
            target.status = Status::ResourceExhausted;
            return Status::Ok;
        }

        const auto length = static_cast<jsize>(view.size);
        const auto array = target.env->NewByteArray(length);

        if (array == nullptr) {
            target.env->ExceptionClear();
            target.status = Status::ResourceExhausted;
            return Status::Ok;
        }

        target.env->SetByteArrayRegion(array, 0, length, reinterpret_cast<const jbyte*>(view.data));
        target.env->SetObjectArrayElement(target.output, 0, array);
        target.env->DeleteLocalRef(array);
        target.status = target.env->ExceptionCheck() ? Status::InvalidArgument : Status::Ok;
        return Status::Ok;
    }
};

}  // namespace polyglue::jni

#endif
