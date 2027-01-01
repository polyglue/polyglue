#ifndef POLYGLUE_JNI_LOOKUP_HPP
#define POLYGLUE_JNI_LOOKUP_HPP

#include <jni.h>

#include <atomic>

namespace polyglue::jni {

// Something JNI finds by name, which a static object looks up once. The JVM can unload the classes of the app with their class loader and load the app binary again for another one, so every load forgets what the last one found.
class Lookup {
   public:
    Lookup(const Lookup&) = delete;
    Lookup& operator=(const Lookup&) = delete;

    static void forgetAll(JNIEnv* env) noexcept {
        for (auto* lookup = first.load(std::memory_order_acquire); lookup != nullptr; lookup = lookup->storedNext) {
            lookup->forget(env);
        }
    }

   protected:
    Lookup() noexcept : storedNext(first.load(std::memory_order_relaxed)) {
        while (!first.compare_exchange_weak(storedNext, this, std::memory_order_release, std::memory_order_relaxed)) {
        }
    }

    ~Lookup() = default;

    virtual void forget(JNIEnv* env) noexcept = 0;

   private:
    static inline std::atomic<Lookup*> first{nullptr};

    Lookup* storedNext;
};

}  // namespace polyglue::jni

#endif
