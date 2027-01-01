#ifndef POLYGLUE_JNI_GLOBAL_HPP
#define POLYGLUE_JNI_GLOBAL_HPP

#include <jni.h>

#include <atomic>
#include <cstdint>
#include <polyglue/jni/environment.hpp>

namespace polyglue::jni {

// Keeps an object of the JVM for native code. Null stays null.
class Global {
   public:
    Global(const Environment& env, jobject object);
    ~Global();
    Global(const Global&) = delete;
    Global& operator=(const Global&) = delete;

    jobject get() const noexcept { return storedReference; }

    // The references that native code holds now, so a check can prove that none is left behind.
    static std::int64_t live() noexcept { return storedLive.load(std::memory_order_relaxed); }

    // Gives back the references whose last owner left on a thread the JVM refused.
    static void drain(JNIEnv* env) noexcept;

   private:
    struct Deferred {
        jobject reference;
        Deferred* next;
    };

    static void release(JNIEnv* env, jobject reference) noexcept;

    static inline std::atomic<std::int64_t> storedLive{0};
    static inline std::atomic<Deferred*> storedDeferred{nullptr};

    jobject storedReference = nullptr;
    // Made with the reference, so the destructor never needs memory.
    Deferred* storedRelease = nullptr;
};

}  // namespace polyglue::jni

#endif
