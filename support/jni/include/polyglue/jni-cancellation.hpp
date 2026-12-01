#ifndef POLYGLUE_JNI_CANCELLATION_HPP
#define POLYGLUE_JNI_CANCELLATION_HPP

#include <jni.h>
#include <polyglue/cancellation.h>

#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

// Publishes a cancellation source or token that Kotlin then owns, and releases it with the right function when the array cannot hold it.
class Cancellation {
   public:
    static polyglue_status publishSource(JNIEnv* env, jlongArray output, polyglue_token source) noexcept {
        if (Values::writeToken(env, output, source)) {
            return POLYGLUE_OK;
        }

        polyglue_cancel_source_release(source);
        return POLYGLUE_INVALID_ARGUMENT;
    }

    static polyglue_status publishToken(JNIEnv* env, jlongArray output, polyglue_token token) noexcept {
        if (Values::writeToken(env, output, token)) {
            return POLYGLUE_OK;
        }

        polyglue_cancel_token_release(token);
        return POLYGLUE_INVALID_ARGUMENT;
    }
};

}  // namespace polyglue::jni

#endif
