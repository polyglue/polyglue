#include <jni.h>

#include <thread>

#include "../native-async/managed-fixture.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AsyncChecks_setCppSensor(JNIEnv*, jobject) {
    return static_cast<jint>(polyglue_async_fixture_set_sensor());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AsyncChecks_setCppMessages(JNIEnv*, jobject) {
    return static_cast<jint>(polyglue_async_fixture_set_messages());
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_AsyncChecks_nativeEchoPending(JNIEnv*, jobject) {
    return polyglue_async_fixture_echo_pending() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AsyncChecks_nativeFinishEcho(JNIEnv*, jobject) {
    polyglue::abi::Status status = polyglue::Status::InternalError;
    std::thread worker([&] { status = polyglue_async_fixture_finish_echo(); });
    worker.join();
    return static_cast<jint>(status);
}
