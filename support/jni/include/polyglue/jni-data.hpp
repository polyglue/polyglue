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

        polyglue_data_release(owner, nullptr);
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
        const auto status = static_cast<Status>(polyglue_data_copy(context, view, &owner, nullptr));
        env->ReleaseByteArrayElements(bytes, elements, JNI_ABORT);
        return status;
    }

    static Status read(JNIEnv* env, abi::Token owner, jobjectArray output) noexcept {
        Target target{env, output};
        const auto status = static_cast<Status>(polyglue_data_read(owner, Data::fill, &target, nullptr));
        return status == Status::Ok ? target.status : status;
    }

    // Copies the elements of a ByteArray into the shared bytes at an offset under a write lease. Bytes past the end fail instead of being cut.
    static Status write(JNIEnv* env, abi::Token owner, jlong offset, jbyteArray bytes) noexcept {
        if (bytes == nullptr || offset < 0) {
            return Status::InvalidArgument;
        }

        Source source{env, bytes, static_cast<std::uint64_t>(offset)};
        const auto status = static_cast<Status>(polyglue_data_write(owner, Data::store, &source, nullptr));
        return status == Status::Ok ? source.status : status;
    }

   private:
    struct Source {
        JNIEnv* env;
        jbyteArray bytes;
        std::uint64_t offset;
        Status status = Status::Ok;
    };

    static abi::Status POLYGLUE_CALL store(void* cookie, abi::MutableBytesView view) {
        auto& source = *static_cast<Source*>(cookie);
        const auto length = static_cast<std::uint64_t>(source.env->GetArrayLength(source.bytes));

        if (source.offset > view.size || length > view.size - source.offset) {
            source.status = Status::InvalidArgument;
            return Status::Ok;
        }

        source.env->GetByteArrayRegion(source.bytes, 0, static_cast<jsize>(length), reinterpret_cast<jbyte*>(view.data + source.offset));
        source.status = source.env->ExceptionCheck() ? Status::InvalidArgument : Status::Ok;
        return Status::Ok;
    }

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
