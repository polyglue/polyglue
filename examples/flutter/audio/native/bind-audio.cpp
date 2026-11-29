#include <polyglue/jni-thread.hpp>
#include <polyglue/jni-values.hpp>

namespace {

JavaVM* vm = nullptr;
jclass host = nullptr;
jmethodID bind_audio = nullptr;

}  // namespace

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* java_vm, void*) {
    const polyglue::jni::Thread thread(java_vm);
    auto* env = thread.environment();

    if (env == nullptr) {
        return JNI_ERR;
    }

    const auto type = env->FindClass("polyglue/example/polyglue_flutter_audio/PlaybackHost");

    if (type == nullptr) {
        return JNI_ERR;
    }

    const auto method = env->GetStaticMethodID(type, "bind", "([J[J)I");

    if (method == nullptr) {
        return JNI_ERR;
    }

    const auto retained = static_cast<jclass>(env->NewGlobalRef(type));

    if (retained == nullptr) {
        return JNI_ERR;
    }

    vm = java_vm;
    host = retained;
    bind_audio = method;
    return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT void JNICALL JNI_OnUnload(JavaVM* java_vm, void*) {
    const polyglue::jni::Thread thread(java_vm);

    if (auto* env = thread.environment()) {
        env->DeleteGlobalRef(host);
    }
}

extern "C" JNIEXPORT pg_status PG_CALL pg_flutter_audio_bind(const pg_token* context, pg_token* output) {
    if (context == nullptr || output == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    if (vm == nullptr) {
        return PG_INVALID_STATE;
    }

    const polyglue::jni::Thread thread(vm);
    auto* env = thread.environment();

    if (env == nullptr) {
        return PG_PROVIDER_FAILED;
    }

    if (env->PushLocalFrame(2) != JNI_OK) {
        env->ExceptionClear();
        return PG_RESOURCE_EXHAUSTED;
    }

    pg_status status = PG_RESOURCE_EXHAUSTED;
    const auto control = env->NewLongArray(4);

    if (control != nullptr && polyglue::jni::write_token(env, control, *context)) {
        const auto owner = env->NewLongArray(4);

        if (owner != nullptr) {
            status = static_cast<pg_status>(env->CallStaticIntMethod(host, bind_audio, control, owner));

            if (env->ExceptionCheck() || (status == PG_OK && !polyglue::jni::read_token(env, owner, *output))) {
                status = PG_PROVIDER_FAILED;
            }
        }
    }

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }

    env->PopLocalFrame(nullptr);
    return status;
}
