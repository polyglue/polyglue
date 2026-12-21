#ifndef VAULT_JNI_FAULT_INJECTOR_HPP
#define VAULT_JNI_FAULT_INJECTOR_HPP

#include <jni.h>
#include <jvmti.h>

namespace vault::sample {

// Replaces the JNI functions that create global roots, allocate Java arrays, reserve local frames or copy Java data, so an armed sweep fails each of them in turn on the calling thread, as a JVM that ran out of memory would.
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
        replaced.NewLongArray = newLongArray;
        replaced.NewIntArray = newIntArray;
        replaced.NewByteArray = newByteArray;
        replaced.NewObjectArray = newObjectArray;
        replaced.NewStringUTF = newStringUtf;
        replaced.PushLocalFrame = pushLocalFrame;
        replaced.EnsureLocalCapacity = ensureLocalCapacity;
        replaced.GetByteArrayElements = getByteArrayElements;
        replaced.GetStringUTFChars = getStringUtfChars;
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

    static jlongArray JNICALL newLongArray(JNIEnv* env, jsize length) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->NewLongArray(env, length);
    }

    static jintArray JNICALL newIntArray(JNIEnv* env, jsize length) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->NewIntArray(env, length);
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

    static jstring JNICALL newStringUtf(JNIEnv* env, const char* text) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->NewStringUTF(env, text);
    }

    static jint JNICALL pushLocalFrame(JNIEnv* env, jint capacity) {
        if (fail()) {
            exhaust(env);
            return JNI_ENOMEM;
        }

        return original->PushLocalFrame(env, capacity);
    }

    static jint JNICALL ensureLocalCapacity(JNIEnv* env, jint capacity) {
        if (fail()) {
            exhaust(env);
            return JNI_ENOMEM;
        }

        return original->EnsureLocalCapacity(env, capacity);
    }

    static jbyte* JNICALL getByteArrayElements(JNIEnv* env, jbyteArray array, jboolean* copied) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->GetByteArrayElements(env, array, copied);
    }

    static const char* JNICALL getStringUtfChars(JNIEnv* env, jstring text, jboolean* copied) {
        if (fail()) {
            exhaust(env);
            return nullptr;
        }

        return original->GetStringUTFChars(env, text, copied);
    }

    static inline jniNativeInterface* original = nullptr;
    static inline jniNativeInterface replaced{};
    static inline jclass outOfMemory = nullptr;
    static inline thread_local long remaining = -1;
    static inline thread_local bool fired = false;
};

}  // namespace vault::sample

#endif
