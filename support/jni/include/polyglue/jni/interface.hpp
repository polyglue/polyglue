#ifndef POLYGLUE_JNI_INTERFACE_HPP
#define POLYGLUE_JNI_INTERFACE_HPP

#include <jni.h>

#include <memory>
#include <polyglue/jni/binding.hpp>
#include <polyglue/jni/convert.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/local.hpp>
#include <polyglue/jni/reference.hpp>
#include <polyglue/weak-ref-abi.hpp>
#include <string>

namespace polyglue::jni {

// Passes the objects of one interface to and from one language.
template <typename T>
class InterfaceType : public Binding {
   public:
    using Binding::Binding;

    virtual std::string descriptor() const = 0;

    // C++ calls a Kotlin or Java object through the runtime, and it gets the object behind a proxy itself.
    virtual std::shared_ptr<T> read(Environment& env, jobject object) const = 0;

    // The object of the language itself when it implements the interface, and a proxy otherwise. The proxy has the most derived interface the object has, so a cast of the language reaches it.
    virtual Local<jobject> write(Environment& env, const std::shared_ptr<T>& object) const = 0;

   protected:
    ~InterfaceType() = default;
};

// The interface in one language. The generated file of the interface sets it while the app binary loads.
template <typename T, typename Language>
struct Interface {
    static inline const InterfaceType<T>* type = nullptr;
};

template <typename T, typename Language>
struct Convert<std::shared_ptr<T>, Language> : ConvertObject<Convert<std::shared_ptr<T>, Language>> {
    using Value = std::shared_ptr<T>;

    static std::string descriptor(const Environment&) { return Interface<T, Language>::type->descriptor(); }
    static Value read(Environment& env, jobject value) { return Interface<T, Language>::type->read(env, value); }
    static Local<jobject> write(Environment& env, const Value& value) { return Interface<T, Language>::type->write(env, value); }
};

// The native part of a PolyGlueWeakRef.
class WeakReference {
   public:
    using Held = Reference<detail::WeakOwner>;

    WeakReference() = delete;

    static abi::Token token(const Environment& env, jobject reference);
    static Local<jobject> wrap(const Environment& env, detail::WeakOwner weak, const Binding& binding);
};

template <typename T, typename Language>
struct Convert<WeakRef<T>, Language> : ConvertObject<Convert<WeakRef<T>, Language>> {
    using Value = WeakRef<T>;

    static std::string descriptor(const Environment&) { return "Lpolyglue/support/PolyGlueWeakRef;"; }
    static Value read(Environment& env, jobject value) { return detail::WeakRefAbi::retain<T>(WeakReference::token(env, value)); }
    static Local<jobject> write(Environment& env, const Value& value) { return WeakReference::wrap(env, detail::WeakRefAbi::bind(value), *Interface<T, Language>::type); }
};

}  // namespace polyglue::jni

#endif
