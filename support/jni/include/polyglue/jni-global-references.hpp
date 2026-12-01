#ifndef POLYGLUE_JNI_GLOBAL_REFERENCES_HPP
#define POLYGLUE_JNI_GLOBAL_REFERENCES_HPP

#include <jni.h>

#include <atomic>
#include <cstdint>

namespace polyglue::jni {

// Every global reference the JNI support creates goes through this class. It counts the live ones, so a check can prove that clearing a slot, replacing an implementation and closing an observation return them to their baseline.
class GlobalReferences {
   public:
    static jobject create(JNIEnv* env, jobject object) noexcept {
        const auto reference = env->NewGlobalRef(object);

        if (reference != nullptr) {
            storedLive.fetch_add(1, std::memory_order_relaxed);
        }

        return reference;
    }

    static void release(JNIEnv* env, jobject reference) noexcept {
        if (reference == nullptr) {
            return;
        }

        env->DeleteGlobalRef(reference);
        storedLive.fetch_sub(1, std::memory_order_relaxed);
    }

    static std::int64_t live() noexcept {
        return storedLive.load(std::memory_order_relaxed);
    }

   private:
    static inline std::atomic<std::int64_t> storedLive{0};
};

}  // namespace polyglue::jni

#endif
