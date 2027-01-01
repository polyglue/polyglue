#ifndef VAULT_JNI_FAULT_INJECTOR_HPP
#define VAULT_JNI_FAULT_INJECTOR_HPP

#include <jni.h>
#include <jvmti.h>

#include <cstdarg>

namespace vault::sample {

// Replaces the JNI functions that create references, objects, arrays and text, so an armed sweep fails each of them in turn on the calling thread, as a JVM that ran out of memory would.
class JniFaultInjector {
   public:
    static bool install(JNIEnv* env) noexcept {
        JavaVM* vm = nullptr;
        jvmtiEnv* tools = nullptr;

        if (env->GetJavaVM(&vm) != JNI_OK || vm->GetEnv(reinterpret_cast<void**>(&tools), JVMTI_VERSION_1_2) != JNI_OK) {
            return false;
        }

        const auto exhausted = env->FindClass("java/lang/OutOfMemoryError");

        if (exhausted == nullptr || tools->GetJNIFunctionTable(&original) != JVMTI_ERROR_NONE) {
            return false;
        }

        outOfMemory = static_cast<jclass>(env->NewGlobalRef(exhausted));
        env->DeleteLocalRef(exhausted);
        replaced = *original;
        replaced.NewGlobalRef = newGlobalRef;
        replaced.NewLocalRef = newLocalRef;
        replaced.NewByteArray = newByteArray;
        replaced.NewObjectArray = newObjectArray;
        replaced.NewObjectA = newObjectA;
        replaced.NewObjectV = newObjectV;
        replaced.NewString = newString;
        return outOfMemory != nullptr && tools->SetJNIFunctionTable(&replaced) == JVMTI_ERROR_NONE;
    }

    static void arm(long point) noexcept {
        fired = false;
        remaining = point;
    }

    static bool disarm() noexcept {
        remaining = -1;
        return fired;
    }

   private:
    static bool fail() noexcept {
        if (remaining == 0) {
            remaining = -1;
            fired = true;
            return true;
        }

        if (remaining > 0) {
            --remaining;
        }

        return false;
    }

    static void exhaust(JNIEnv* env) noexcept {
        env->ThrowNew(outOfMemory, "Injected JNI allocation failure");
    }

    static jobject JNICALL newGlobalRef(JNIEnv* env, jobject object) {
        return fail() ? nullptr : original->NewGlobalRef(env, object);
    }

    static jobject JNICALL newLocalRef(JNIEnv* env, jobject object) {
        return fail() ? nullptr : original->NewLocalRef(env, object);
    }

    static jbyteArray JNICALL newByteArray(JNIEnv* env, jsize length) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->NewByteArray(env, length);
    }

    static jobjectArray JNICALL newObjectArray(JNIEnv* env, jsize length, jclass type, jobject initial) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->NewObjectArray(env, length, type, initial);
    }

    static jobject JNICALL newObjectA(JNIEnv* env, jclass type, jmethodID constructor, const jvalue* arguments) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->NewObjectA(env, type, constructor, arguments);
    }

    static jobject JNICALL newObjectV(JNIEnv* env, jclass type, jmethodID constructor, va_list arguments) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->NewObjectV(env, type, constructor, arguments);
    }

    static jstring JNICALL newString(JNIEnv* env, const jchar* text, jsize length) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->NewString(env, text, length);
    }

    static inline jniNativeInterface* original = nullptr;
    static inline jniNativeInterface replaced{};
    static inline jclass outOfMemory = nullptr;
    static inline thread_local long remaining = -1;
    static inline thread_local bool fired = false;
};

}  // namespace vault::sample

#endif
