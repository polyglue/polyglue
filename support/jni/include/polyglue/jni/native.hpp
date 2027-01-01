#ifndef POLYGLUE_JNI_NATIVE_HPP
#define POLYGLUE_JNI_NATIVE_HPP

#include <jni.h>

#include <cstdint>
#include <memory>
#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/local.hpp>
#include <polyglue/jni/member-lookup.hpp>
#include <string>

namespace polyglue::jni {

// The native part of a NativeObject of the JVM, which owns it until the collector frees the object.
class Native {
   public:
    Native() = default;
    virtual ~Native() = default;
    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    // Gives back what the object holds at once. A later use fails with StaleHandle.
    virtual void release() noexcept {}

    // Creates the object of the JVM through its constructor, which takes the address of the native part.
    static Local<jobject> wrap(const Environment& env, const ClassLookup& type, const MethodLookup& constructor, std::unique_ptr<Native> native) {
        const jvalue address{.j = static_cast<jlong>(reinterpret_cast<std::uintptr_t>(native.get()))};
        auto object = env.created(env->NewObjectA(type.get(env).get(), constructor.get(env), &address));
        (void)native.release();
        return object;
    }

    static std::string constructorSignature(const Environment&) { return "(J)V"; }

    // The native part of an object, or null for an object of another kind.
    template <typename T>
    static T* of(const Environment& env, jobject object) {
        return object != nullptr && type().holds(env, object) ? dynamic_cast<T*>(held(env, object)) : nullptr;
    }

    // The native part of the object whose own native function runs.
    template <typename T>
    static T& self(const Environment& env, jobject object) {
        return dynamic_cast<T&>(*held(env, object));
    }

    static Native* at(jlong address) noexcept { return reinterpret_cast<Native*>(static_cast<std::uintptr_t>(address)); }

   private:
    static Native* held(const Environment& env, jobject object) {
        // clang-format off
        static const FieldLookup address(type(), "storedAddress", [](const Environment&) { return std::string("J"); });
        // clang-format on
        return at(env->GetLongField(object, address.get(env)));
    }

    static const ClassLookup& type() {
        static const ClassLookup stored("polyglue/support/NativeObject");
        return stored;
    }
};

}  // namespace polyglue::jni

#endif
