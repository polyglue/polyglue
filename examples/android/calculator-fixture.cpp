#include <polyglue/jni-values.hpp>
#include <thread>

#include "calculator-interop.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_openContext(JNIEnv* env, jobject, jlongArray output) {
    polyglue_token context{};
    const auto status = polyglue_context_open(&context);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    if (!polyglue_jni::Values::writeToken(env, output, context)) {
        polyglue_context_close(context);
        polyglue_context_release(context);
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return POLYGLUE_OK;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_closeContext(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token context{};

    if (!polyglue_jni::Values::readToken(env, input, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_context_close(context));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_releaseContext(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token context{};

    if (!polyglue_jni::Values::readToken(env, input, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_context_release(context));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_bindCpp(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    polyglue_token context{};

    if (!polyglue_jni::Values::readToken(env, input, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = bind_cpp_calculator(context, &owner);
    return polyglue_jni::Values::statusWord(status == POLYGLUE_OK ? polyglue_jni::Values::publishOwner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyKotlin(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token owner{};

    if (!polyglue_jni::Values::readToken(env, input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(verify_foreign_calculator(owner));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_releaseOnCppThread(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token owner{};

    if (!polyglue_jni::Values::readToken(env, input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    try {
        polyglue_status status = POLYGLUE_INTERNAL_ERROR;
        // clang-format off
        std::thread thread([&] {
            status = polyglue_provider_release(owner);
        });
        // clang-format on
        thread.join();
        return polyglue_jni::Values::statusWord(status);
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}
