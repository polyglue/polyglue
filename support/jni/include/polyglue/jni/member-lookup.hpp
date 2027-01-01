#ifndef POLYGLUE_JNI_MEMBER_LOOKUP_HPP
#define POLYGLUE_JNI_MEMBER_LOOKUP_HPP

#include <jni.h>

#include <atomic>
#include <functional>
#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/lookup.hpp>
#include <string>
#include <utility>

namespace polyglue::jni {

// One method or field of a class. Find is the JNI function that finds it. The JVM keeps its identifier valid as long as the class is loaded.
template <typename Id, Id (JNIEnv::*Find)(jclass, const char*, const char*)>
class MemberLookup final : public Lookup {
   public:
    // A signature can name a class of the app that only the JVM knows, so it is written when the member is found.
    using Signature = std::function<std::string(const Environment& env)>;

    MemberLookup(const ClassLookup& owner, const char* name, Signature signature) : storedOwner(owner), storedName(name), storedSignature(std::move(signature)) {}

    Id get(const Environment& env) const {
        auto id = storedId.load(std::memory_order_acquire);

        if (id == nullptr) {
            const auto signature = storedSignature(env);
            id = (env.get()->*Find)(storedOwner.get(env).get(), storedName, signature.c_str());
            env.check();
            storedId.store(id, std::memory_order_release);
        }

        return id;
    }

   private:
    void forget(JNIEnv*) noexcept override { storedId.store(nullptr); }

    const ClassLookup& storedOwner;
    const char* const storedName;
    const Signature storedSignature;
    mutable std::atomic<Id> storedId{nullptr};
};

using MethodLookup = MemberLookup<jmethodID, &JNIEnv::GetMethodID>;
using StaticMethodLookup = MemberLookup<jmethodID, &JNIEnv::GetStaticMethodID>;
using FieldLookup = MemberLookup<jfieldID, &JNIEnv::GetFieldID>;
using StaticFieldLookup = MemberLookup<jfieldID, &JNIEnv::GetStaticFieldID>;

}  // namespace polyglue::jni

#endif
