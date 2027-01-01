#include <jni.h>

#include <system_error>
#include <thread>

#include "../native-values/values-interop.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_setCpp(JNIEnv*, jobject) {
    return static_cast<jint>(set_cpp_value_store_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_verifyKotlin(JNIEnv*, jobject) {
    polyglue::abi::Status status = polyglue::Status::InternalError;

    try {
        std::thread worker([&] { status = verify_value_store_service(); });
        worker.join();
    } catch (const std::system_error&) {
        return static_cast<jint>(polyglue::Status::ResourceExhausted);
    }

    return static_cast<jint>(status);
}
