#include <polyglue/jni-services.hpp>

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeContext(JNIEnv* env, jclass, jlongArray output) {
    return polyglue::jni::Values::statusWord(polyglue::jni::Services::context(env, output));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeHost(JNIEnv* env, jclass, jlongArray output) {
    return polyglue::jni::Values::statusWord(polyglue::jni::Host::scope(env, output));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeClose(JNIEnv*, jclass, jlong timeoutMilliseconds) {
    return polyglue::jni::Values::statusWord(polyglue::jni::Host::close(timeoutMilliseconds));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceChanges_nativeClose(JNIEnv* env, jclass, jlongArray observation) {
    polyglue::abi::Token token{};
    return polyglue::jni::Values::readToken(env, observation, token) ? polyglue::jni::Values::statusWord(polyglue_service_observation_close(token, nullptr)) : polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
}
