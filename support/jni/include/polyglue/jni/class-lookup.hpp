#ifndef POLYGLUE_JNI_CLASS_LOOKUP_HPP
#define POLYGLUE_JNI_CLASS_LOOKUP_HPP

#include <jni.h>

#include <atomic>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/local.hpp>
#include <polyglue/jni/lookup.hpp>
#include <polyglue/jni/machine.hpp>
#include <string>
#include <utility>

namespace polyglue::jni {

// One class, by its name with slashes.
class ClassLookup final : public Lookup {
   public:
    explicit ClassLookup(std::string name) : storedName(std::move(name)) {}

    std::string descriptor() const { return "L" + storedName + ";"; }

    Local<jclass> get(const Environment& env) const {
        auto known = storedClass.load(std::memory_order_acquire);

        if (known != nullptr) {
            return env.created(static_cast<jclass>(env->NewLocalRef(known)));
        }

        auto found = Machine::find(env, storedName);
        const auto created = env->NewWeakGlobalRef(found.get());

        // Another thread can find the class at the same time.
        if (created != nullptr && !storedClass.compare_exchange_strong(known, created, std::memory_order_acq_rel)) {
            env->DeleteWeakGlobalRef(created);
        }

        return found;
    }

    bool holds(const Environment& env, jobject object) const { return env->IsInstanceOf(object, get(env).get()) == JNI_TRUE; }

   private:
    void forget(JNIEnv* env) noexcept override {
        if (const auto known = storedClass.exchange(nullptr); known != nullptr) {
            env->DeleteWeakGlobalRef(known);
        }
    }

    const std::string storedName;
    mutable std::atomic<jweak> storedClass{nullptr};
};

}  // namespace polyglue::jni

#endif
