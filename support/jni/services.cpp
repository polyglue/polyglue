#include <polyglue/jni-services.hpp>

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeContext(JNIEnv* env, jclass, jlongArray output) {
    return polyglue_jni::Values::statusWord(polyglue_jni::Services::context(env, output));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceChanges_nativeClose(JNIEnv* env, jclass, jlongArray observation) {
    polyglue_token token{};
    return polyglue_jni::Values::readToken(env, observation, token) ? polyglue_jni::Values::statusWord(polyglue_service_observation_close(token)) : POLYGLUE_INVALID_ARGUMENT;
}
