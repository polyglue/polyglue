#include <polyglue/data.h>

#include <cstdint>
#include <polyglue/jni-data.hpp>
#include <polyglue/jni-values.hpp>

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeAllocate(JNIEnv* env, jclass, jlongArray context, jlong size, jlongArray output) {
    polyglue_token runtime{};

    if (size < 0 || !polyglue_jni::Values::readToken(env, context, runtime)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = polyglue_data_allocate(runtime, static_cast<std::uint64_t>(size), &owner);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    return polyglue_jni::Values::statusWord(polyglue_jni::Data::publish(env, output, owner));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeCopy(JNIEnv* env, jclass, jlongArray context, jbyteArray bytes, jlongArray output) {
    polyglue_token runtime{};

    if (bytes == nullptr || !polyglue_jni::Values::readToken(env, context, runtime)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = polyglue_jni::Data::copy(env, runtime, bytes, owner);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    return polyglue_jni::Values::statusWord(polyglue_jni::Data::publish(env, output, owner));
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_PolyGlueData_nativeCopyCount(JNIEnv* env, jclass, jlongArray output) {
    std::uint64_t copies = 0;
    std::uint64_t bytes = 0;
    polyglue_data_copy_count(&copies, &bytes);
    const jlong words[] = {static_cast<jlong>(copies), static_cast<jlong>(bytes)};
    env->SetLongArrayRegion(output, 0, 2, words);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeSize(JNIEnv* env, jclass, jlongArray owner, jlongArray output) {
    polyglue_token token{};

    if (!polyglue_jni::Values::readToken(env, owner, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    std::uint64_t size = 0;
    const auto status = polyglue_data_size(token, &size);

    if (status == POLYGLUE_OK) {
        const auto word = static_cast<jlong>(size);
        env->SetLongArrayRegion(output, 0, 1, &word);
    }

    return polyglue_jni::Values::statusWord(status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeSlice(JNIEnv* env, jclass, jlongArray owner, jlong offset, jlong length, jlongArray output) {
    polyglue_token token{};

    if (offset < 0 || length < 0 || !polyglue_jni::Values::readToken(env, owner, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token slice{};
    const auto status = polyglue_data_slice(token, static_cast<std::uint64_t>(offset), static_cast<std::uint64_t>(length), &slice);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    return polyglue_jni::Values::statusWord(polyglue_jni::Data::publish(env, output, slice));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeRead(JNIEnv* env, jclass, jlongArray owner, jobjectArray output) {
    polyglue_token token{};

    if (output == nullptr || !polyglue_jni::Values::readToken(env, owner, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_jni::Data::read(env, token, output));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeRelease(JNIEnv* env, jclass, jlongArray owner) {
    polyglue_token token{};

    if (!polyglue_jni::Values::readToken(env, owner, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_data_release(token));
}
