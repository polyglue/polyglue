#include <polyglue/data.h>

#include <cstdint>
#include <polyglue/jni-data.hpp>
#include <polyglue/jni-values.hpp>

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeAllocate(JNIEnv* env, jclass, jlongArray context, jlong size, jlongArray output) {
    polyglue::abi::Token runtime{};

    if (size < 0 || !polyglue::jni::Values::readToken(env, context, runtime)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token owner{};
    const auto status = polyglue_data_allocate(runtime, static_cast<std::uint64_t>(size), &owner, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Data::publish(env, output, owner));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeCopy(JNIEnv* env, jclass, jlongArray context, jbyteArray bytes, jlongArray output) {
    polyglue::abi::Token runtime{};

    if (bytes == nullptr || !polyglue::jni::Values::readToken(env, context, runtime)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token owner{};
    const auto status = polyglue::jni::Data::copy(env, runtime, bytes, owner);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Data::publish(env, output, owner));
}

extern "C" JNIEXPORT void JNICALL Java_polyglue_support_PolyGlueData_nativeCopyCount(JNIEnv* env, jclass, jlongArray output) {
    std::uint64_t copies = 0;
    std::uint64_t bytes = 0;
    polyglue_data_copy_count(&copies, &bytes);
    const jlong words[] = {static_cast<jlong>(copies), static_cast<jlong>(bytes)};
    env->SetLongArrayRegion(output, 0, 2, words);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeSize(JNIEnv* env, jclass, jlongArray owner, jlongArray output) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, owner, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    std::uint64_t size = 0;
    const auto status = polyglue_data_size(token, &size, nullptr);

    if (status == polyglue::Status::Ok) {
        const auto word = static_cast<jlong>(size);
        env->SetLongArrayRegion(output, 0, 1, &word);
    }

    return polyglue::jni::Values::statusWord(status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeSlice(JNIEnv* env, jclass, jlongArray owner, jlong offset, jlong length, jlongArray output) {
    polyglue::abi::Token token{};

    if (offset < 0 || length < 0 || !polyglue::jni::Values::readToken(env, owner, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token slice{};
    const auto status = polyglue_data_slice(token, static_cast<std::uint64_t>(offset), static_cast<std::uint64_t>(length), &slice, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Data::publish(env, output, slice));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeRead(JNIEnv* env, jclass, jlongArray owner, jobjectArray output) {
    polyglue::abi::Token token{};

    if (output == nullptr || !polyglue::jni::Values::readToken(env, owner, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Data::read(env, token, output));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeWrite(JNIEnv* env, jclass, jlongArray owner, jlong offset, jbyteArray bytes) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, owner, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Data::write(env, token, offset, bytes));
}

// A new reference to the same storage, so a JVM implementation keeps a DataRef its caller lent, or hands one to its caller.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeRetain(JNIEnv* env, jclass, jlongArray owner, jlongArray output) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, owner, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token retained{};
    const auto status = polyglue_data_retain(token, &retained, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Data::publish(env, output, retained));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueData_nativeRelease(JNIEnv* env, jclass, jlongArray owner) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, owner, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_data_release(token, nullptr));
}
