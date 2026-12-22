#ifndef POLYGLUE_JNI_WEAK_HPP
#define POLYGLUE_JNI_WEAK_HPP

#include <jni.h>
#include <polyglue/abi.h>

#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

// A weak ticket crosses to the JVM as its four token words, and a ticket that cannot reach the JVM is released here.
class Weak {
   public:
    static Status publish(JNIEnv* env, jlongArray output, abi::Token weak) noexcept {
        if (Values::writeToken(env, output, weak)) {
            return Status::Ok;
        }

        polyglue_weak_release(weak, nullptr);
        return Status::InvalidArgument;
    }
};

}  // namespace polyglue::jni

#endif
