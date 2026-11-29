#include <polyglue/jni-values.hpp>
#include <thread>

#include "calculator-interop.h"

namespace pg_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_openContext(JNIEnv* env, jobject, jlongArray output) {
    pg_token context{};
    const auto status = pg_context_open(&context);

    if (status != PG_OK) {
        return pg_jni::status_word(status);
    }

    if (!pg_jni::write_token(env, output, context)) {
        pg_context_close(context);
        pg_context_release(context);
        return PG_INVALID_ARGUMENT;
    }

    return PG_OK;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_closeContext(JNIEnv* env, jobject, jlongArray input) {
    pg_token context{};

    if (!pg_jni::read_token(env, input, context)) {
        return PG_INVALID_ARGUMENT;
    }

    return pg_jni::status_word(pg_context_close(context));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_releaseContext(JNIEnv* env, jobject, jlongArray input) {
    pg_token context{};

    if (!pg_jni::read_token(env, input, context)) {
        return PG_INVALID_ARGUMENT;
    }

    return pg_jni::status_word(pg_context_release(context));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_bindCpp(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    pg_token context{};

    if (!pg_jni::read_token(env, input, context)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token owner{};
    const auto status = bind_cpp_calculator(context, &owner);
    return pg_jni::status_word(status == PG_OK ? pg_jni::publish_owner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyKotlin(JNIEnv* env, jobject, jlongArray input) {
    pg_token owner{};

    if (!pg_jni::read_token(env, input, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    return pg_jni::status_word(verify_foreign_calculator(owner));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_releaseOnCppThread(JNIEnv* env, jobject, jlongArray input) {
    pg_token owner{};

    if (!pg_jni::read_token(env, input, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    try {
        pg_status status = PG_INTERNAL_ERROR;
        // clang-format off
        std::thread thread([&] {
            status = pg_provider_release(owner);
        });
        // clang-format on
        thread.join();
        return pg_jni::status_word(status);
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}
