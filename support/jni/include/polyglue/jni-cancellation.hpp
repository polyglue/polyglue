#ifndef POLYGLUE_JNI_CANCELLATION_HPP
#define POLYGLUE_JNI_CANCELLATION_HPP

#include <jni.h>
#include <polyglue/cancellation.h>

#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

// Publishes a cancellation source or token that Kotlin then owns, and releases it with the right function when the array cannot hold it.
class Cancellation {
   public:
    static Status publishSource(JNIEnv* env, jlongArray output, abi::Token source) noexcept {
        if (Values::writeToken(env, output, source)) {
            return Status::Ok;
        }

        polyglue_cancel_source_release(source, nullptr);
        return Status::InvalidArgument;
    }

    static Status publishToken(JNIEnv* env, jlongArray output, abi::Token token) noexcept {
        if (Values::writeToken(env, output, token)) {
            return Status::Ok;
        }

        polyglue_cancel_token_release(token, nullptr);
        return Status::InvalidArgument;
    }
};

}  // namespace polyglue::jni

#endif
