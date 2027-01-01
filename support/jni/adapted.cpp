#include <polyglue/jni/adapted.hpp>
#include <polyglue/jni/text.hpp>

namespace polyglue::jni {

// The methods of ExternalConversion.
struct ConversionType {
    using Type = Names<"polyglue/support/ExternalConversion">;

    // clang-format off
    const MethodLookup descriptor{Type::type(), "descriptor", [](const Environment&) { return std::string("()Ljava/lang/String;"); }};
    // clang-format on
    const MethodLookup write{Type::type(), "write", conversion};
    const MethodLookup read{Type::type(), "read", conversion};

    static std::string conversion(const Environment&) { return "(Ljava/lang/Object;)Ljava/lang/Object;"; }

    static const ConversionType& get() {
        static const ConversionType stored;
        return stored;
    }
};

std::string Adapter::descriptor(const Environment& env) const {
    const auto text = env.created(static_cast<jstring>(env->CallObjectMethod(instance(env).get(), ConversionType::get().descriptor.get(env))));
    Environment part(env.get());
    return Text::read(part, text.get());
}

Local<jobject> Adapter::toRepresentation(const Environment& env, jobject value) const {
    return env.own(env->CallObjectMethod(instance(env).get(), ConversionType::get().write.get(env), value));
}

Local<jobject> Adapter::fromRepresentation(const Environment& env, jobject value) const {
    return env.own(env->CallObjectMethod(instance(env).get(), ConversionType::get().read.get(env), value));
}

}  // namespace polyglue::jni
