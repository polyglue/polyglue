#include <polyglue/jni/collections.hpp>
#include <polyglue/jni/convert-containers.hpp>
#include <polyglue/jni/convert-support.hpp>
#include <polyglue/jni/convert.hpp>

namespace polyglue::jni {

// The functions of the support that hold a uint64 in a BigInteger.
struct Unsigned {
    using Type = Names<"polyglue/support/UnsignedValues">;

    // clang-format off
    const StaticMethodLookup from{Type::type(), "fromUnsigned", [](const Environment&) { return std::string("(Ljava/math/BigInteger;)J"); }};
    const StaticMethodLookup to{Type::type(), "toUnsigned", [](const Environment&) { return std::string("(J)Ljava/math/BigInteger;"); }};
    // clang-format on

    static const Unsigned& get() {
        static const Unsigned stored;
        return stored;
    }
};

std::uint64_t Convert<std::uint64_t, Java>::read(Environment& env, jobject value) {
    Environment::require(value);
    const auto number = env->CallStaticLongMethod(Unsigned::Type::type().get(env).get(), Unsigned::get().from.get(env), value);
    env.check();
    return static_cast<std::uint64_t>(number);
}

Local<jobject> Convert<std::uint64_t, Java>::write(Environment& env, std::uint64_t value) {
    return env.created(env->CallStaticObjectMethod(Unsigned::Type::type().get(env).get(), Unsigned::get().to.get(env), static_cast<jlong>(value)));
}

std::string TimeTypes::descriptor(const Environment& env, const char* type) {
    static const ClassLookup values("polyglue/support/TimeValues");
    // clang-format off
    static const StaticMethodLookup method(values, "descriptor", [](const Environment&) { return std::string("(Ljava/lang/String;)Ljava/lang/String;"); });
    // clang-format on
    const auto name = Text::write(env, type);
    const auto found = env.created(static_cast<jstring>(env->CallStaticObjectMethod(values.get(env).get(), method.get(env), name.get())));
    Environment part(env.get());
    return Text::read(part, found.get());
}

std::vector<std::uint64_t> Convert<Array<std::uint64_t>, Java>::read(Environment& env, jobject value) {
    Environment::require(value);
    const Local<jobjectArray> elements(env.get(), env->NewLocalRef(value));
    env.limits.items(static_cast<std::uint64_t>(env->GetArrayLength(elements.get())), sizeof(std::uint64_t));
    Value result;
    // clang-format off
    Collections::each(env, elements, [&](jobject element) { result.push_back(Convert<std::uint64_t, Java>::read(env, element)); });
    // clang-format on
    return result;
}

Local<jobject> Convert<Array<std::uint64_t>, Java>::write(Environment& env, const Value& value) {
    env.limits.items(value.size(), sizeof(std::uint64_t));
    const auto type = Names<"java/math/BigInteger">::type().get(env);
    auto result = env.created(env->NewObjectArray(static_cast<jsize>(value.size()), type.get(), nullptr));
    jsize index = 0;

    for (const auto item : value) {
        const auto element = Convert<std::uint64_t, Java>::write(env, item);
        env->SetObjectArrayElement(result.get(), index++, element.get());
        env.check();
    }

    return result;
}

Uuid ConvertUuid::read(const Environment& env, jobject value) {
    // clang-format off
    static const MethodLookup most(Names<"java/util/UUID">::type(), "getMostSignificantBits", [](const Environment&) { return std::string("()J"); });
    static const MethodLookup least(Names<"java/util/UUID">::type(), "getLeastSignificantBits", [](const Environment&) { return std::string("()J"); });
    // clang-format on
    Environment::require(value);
    const auto high = env->CallLongMethod(value, most.get(env));
    env.check();
    const auto low = env->CallLongMethod(value, least.get(env));
    env.check();
    const std::uint64_t words[] = {static_cast<std::uint64_t>(high), static_cast<std::uint64_t>(low)};
    Uuid::Bytes bytes{};

    for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] = static_cast<std::uint8_t>(words[index / 8] >> (56 - 8 * (index % 8)));
    }

    return Uuid(bytes);
}

Local<jobject> ConvertUuid::write(const Environment& env, const Uuid& value) {
    // clang-format off
    static const MethodLookup constructor(Names<"java/util/UUID">::type(), "<init>", [](const Environment&) { return std::string("(JJ)V"); });
    // clang-format on
    std::uint64_t words[2]{};
    const auto& bytes = value.bytes();

    for (std::size_t index = 0; index < bytes.size(); ++index) {
        words[index / 8] = (words[index / 8] << 8) | bytes[index];
    }

    return env.created(env->NewObject(Names<"java/util/UUID">::type().get(env).get(), constructor.get(env), static_cast<jlong>(words[0]), static_cast<jlong>(words[1])));
}

}  // namespace polyglue::jni
