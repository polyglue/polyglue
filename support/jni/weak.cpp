#include <memory>
#include <polyglue/jni/interface.hpp>
#include <polyglue/jni/machine.hpp>
#include <polyglue/jni/native-function.hpp>
#include <polyglue/jni/native.hpp>
#include <polyglue/runtime-call.hpp>

namespace polyglue::jni {

abi::Token WeakReference::token(const Environment& env, jobject reference) {
    Environment::require(reference);
    return Native::self<Held>(env, reference).token();
}

Local<jobject> WeakReference::wrap(const Environment& env, detail::WeakOwner weak, const Binding& binding) {
    static const ClassLookup type("polyglue/support/PolyGlueWeakRef");
    static const MethodLookup constructor(type, "<init>", Native::constructorSignature);
    Machine::hold(weak.token());
    return Native::wrap(env, type, constructor, std::make_unique<Held>(std::move(weak), binding));
}

}  // namespace polyglue::jni

using polyglue::jni::Environment;
using polyglue::jni::Native;
using polyglue::jni::NativeFunction;
using polyglue::jni::WeakReference;

// clang-format off
extern "C" {

JNIEXPORT jlong JNICALL Java_polyglue_support_PolyGlueWeakRef_weaken(JNIEnv* jni, jclass, jobject value) {
    return NativeFunction::run(jni, [&](Environment& env) {
        Environment::require(value);
        const auto* reference = Native::of<polyglue::jni::Reference<polyglue::detail::Owner>>(env, value);

        if (reference == nullptr) {
            Environment::refuse("An object that Kotlin or Java implements has no native owner to weaken");
        }

        polyglue::abi::Token weak{};
        polyglue::detail::RuntimeCall runtime;
        runtime.require(polyglue_provider_weaken(reference->token(), &weak, runtime.details()));
        polyglue::detail::WeakOwner owner(weak);
        polyglue::jni::Machine::hold(weak);
        auto held = std::make_unique<WeakReference::Held>(std::move(owner), reference->binding());
        return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(static_cast<Native*>(held.release())));
    });
}

JNIEXPORT jobject JNICALL Java_polyglue_support_PolyGlueWeakRef_lock(JNIEnv* jni, jobject self) {
    return NativeFunction::run(jni, [&](Environment& env) -> jobject {
        const auto& weak = Native::self<WeakReference::Held>(env, self);
        polyglue::abi::Token owner{};
        std::uint32_t present = 0;
        polyglue::detail::RuntimeCall runtime;
        runtime.require(polyglue_weak_upgrade(weak.token(), &owner, &present, runtime.details()));
        const polyglue::detail::Owner owned(owner);
        return present == 0 ? nullptr : weak.binding().open(env, owned.token()).release();
    });
}

}
// clang-format on
