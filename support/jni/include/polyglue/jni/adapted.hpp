#ifndef POLYGLUE_JNI_ADAPTED_HPP
#define POLYGLUE_JNI_ADAPTED_HPP

#include <jni.h>

#include <polyglue/bridge/external.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/jni/class.hpp>
#include <polyglue/jni/convert-values.hpp>
#include <polyglue/jni/convert.hpp>
#include <string>
#include <utility>

namespace polyglue::jni {

// Calls the ExternalConversion that a generated class makes of the adapter of the app.
class Adapter {
   public:
    explicit Adapter(const char* name) : storedType(name), storedInstance(storedType, "INSTANCE", [this](const Environment&) { return storedType.descriptor(); }) {}

    // The app names the type, so only its class knows how JNI writes it.
    std::string descriptor(const Environment& env) const;
    Local<jobject> toRepresentation(const Environment& env, jobject value) const;
    Local<jobject> fromRepresentation(const Environment& env, jobject value) const;

   private:
    Local<jobject> instance(const Environment& env) const { return env.created(env->GetStaticObjectField(storedType.get(env).get(), storedInstance.get(env))); }

    const ClassLookup storedType;
    const StaticFieldLookup storedInstance;
};

// An external type that an adapter of the app converts in one language. Generated code derives from it, because its C++ type can be another one of the IDL.
template <typename T, typename Value, bridge::Name Conversion>
struct Adapted {
    using Type = T;
    using Representation = Value;

    static const Adapter& adapter() {
        static const Adapter stored(Conversion.text);
        return stored;
    }
};

template <typename T, typename Language>
    requires requires { typename T::Representation; T::adapter(); }
struct Convert<T, Language> : ConvertObject<Convert<T, Language>> {
    using Value = typename T::Type;
    using Item = Convert<typename T::Representation, Language>;

    static std::string descriptor(const Environment& env) { return T::adapter().descriptor(env); }

    static Value read(Environment& env, jobject value) {
        Environment::require(value);
        const auto representation = T::adapter().toRepresentation(env, value);

        if constexpr (External<Value>) {
            return bridge::External<Value>::read(Item::readObject(env, representation.get()));
        } else {
            return Item::readObject(env, representation.get());
        }
    }

    static Local<jobject> write(Environment& env, const Value& value) {
        Local<jobject> representation;

        if constexpr (External<Value>) {
            representation = Item::writeObject(env, bridge::External<Value>::write(value));
        } else {
            representation = Item::writeObject(env, value);
        }

        return T::adapter().fromRepresentation(env, representation.get());
    }
};

}  // namespace polyglue::jni

#endif
