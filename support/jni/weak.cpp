#include <polyglue/abi.h>

#include <cstdint>
#include <polyglue/jni-values.hpp>
#include <polyglue/jni-weak.hpp>

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueWeakRef_nativeWeaken(JNIEnv* env, jclass, jlongArray owner, jlongArray output) {
    polyglue::abi::Token strong{};

    if (!polyglue::jni::Values::readToken(env, owner, strong)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token weak{};
    const auto status = polyglue_provider_weaken(strong, &weak, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Weak::publish(env, output, weak));
}

// Writes a new owner token and a present flag of 1 while the implementation lives, and a present flag of 0 after its last owner has gone.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueWeakRef_nativeUpgrade(JNIEnv* env, jclass, jlongArray weak, jlongArray owner, jlongArray present) {
    polyglue::abi::Token ticket{};

    if (present == nullptr || env->GetArrayLength(present) != 1 || !polyglue::jni::Values::readToken(env, weak, ticket)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token strong{};
    std::uint32_t live = 0;
    const auto status = polyglue_weak_upgrade(ticket, &strong, &live, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    if (live == 0) {
        return polyglue::jni::Values::statusWord(polyglue::Status::Ok);
    }

    if (!polyglue::jni::Values::writeToken(env, owner, strong)) {
        polyglue_provider_release(strong, nullptr);
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    const jlong flag = 1;
    env->SetLongArrayRegion(present, 0, 1, &flag);
    return polyglue::jni::Values::statusWord(polyglue::Status::Ok);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueWeakRef_nativeRetain(JNIEnv* env, jclass, jlongArray weak, jlongArray output) {
    polyglue::abi::Token ticket{};

    if (!polyglue::jni::Values::readToken(env, weak, ticket)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token retained{};
    const auto status = polyglue_weak_retain(ticket, &retained, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Weak::publish(env, output, retained));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueWeakRef_nativeRelease(JNIEnv* env, jclass, jlongArray weak) {
    polyglue::abi::Token ticket{};

    if (!polyglue::jni::Values::readToken(env, weak, ticket)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_weak_release(ticket, nullptr));
}
