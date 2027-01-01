#ifndef POLYGLUE_JNI_CONVERT_HPP
#define POLYGLUE_JNI_CONVERT_HPP

#include <jni.h>

#include <concepts>
#include <cstdint>
#include <limits>
#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/class.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/language.hpp>
#include <polyglue/jni/local.hpp>
#include <polyglue/jni/member-lookup.hpp>
#include <polyglue/jni/primitive.hpp>
#include <polyglue/jni/text.hpp>
#include <polyglue/text.hpp>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue::jni {

// How a C++ type crosses to one language of the JVM.
//
// Value is the C++ type and Direct its type in JNI: a primitive one, or jobject. descriptor names it in the signature of a method, read checks it, and write makes it. A list, an optional value and a lambda hold objects only, which the functions with Object in their names convert.
template <typename T, typename Language>
struct Convert;

// The object functions of a type that is always an object.
template <typename Self>
struct ConvertObject {
    using Direct = jobject;

    static std::string objectDescriptor(const Environment& env) { return Self::descriptor(env); }
    static auto readObject(Environment& env, jobject value) { return Self::read(env, value); }
    static auto writeObject(Environment& env, auto&& value) { return Self::write(env, std::forward<decltype(value)>(value)); }
};

// The class that holds a primitive value as an object. Kotlin gives an unsigned number a class of its own, whose functions have other names.
template <bridge::Name Type, typename Primitive, bridge::Name Wrap, bridge::Name Unwrap>
struct Box {
    static const ClassLookup& type() { return Names<Type>::type(); }

    static Primitive read(const Environment& env, jobject value) {
        // clang-format off
        static const MethodLookup unwrap(type(), Unwrap.text, [](const Environment&) { return std::string("()") + jni::Primitive<Primitive>::descriptor; });
        // clang-format on
        Environment::require(value);

        if (!type().holds(env, value)) {
            Environment::refuse("A value has another class than its type");
        }

        const auto result = (env.get()->*jni::Primitive<Primitive>::call)(value, unwrap.get(env), nullptr);
        env.check();
        return result;
    }

    static Local<jobject> write(const Environment& env, Primitive value) {
        // clang-format off
        static const StaticMethodLookup wrap(type(), Wrap.text, [](const Environment&) { return std::string("(") + jni::Primitive<Primitive>::descriptor + ")" + type().descriptor(); });
        // clang-format on
        jvalue argument{};
        argument.*jni::Primitive<Primitive>::argument = value;
        return env.created(env->CallStaticObjectMethodA(type().get(env).get(), wrap.get(env), &argument));
    }
};

// The type of a number in one language. Java has no unsigned types, so an unsigned number takes the next larger one there.
template <typename T, typename Language>
struct Scalar;

template <typename Primitive, typename Holder>
struct ScalarType {
    using Direct = Primitive;
    using Boxed = Holder;
};

template <typename Language>
struct Scalar<bool, Language> : ScalarType<jboolean, Box<"java/lang/Boolean", jboolean, "valueOf", "booleanValue">> {};
template <typename Language>
struct Scalar<std::int8_t, Language> : ScalarType<jbyte, Box<"java/lang/Byte", jbyte, "valueOf", "byteValue">> {};
template <typename Language>
struct Scalar<std::int16_t, Language> : ScalarType<jshort, Box<"java/lang/Short", jshort, "valueOf", "shortValue">> {};
template <typename Language>
struct Scalar<std::int32_t, Language> : ScalarType<jint, Box<"java/lang/Integer", jint, "valueOf", "intValue">> {};
template <typename Language>
struct Scalar<std::int64_t, Language> : ScalarType<jlong, Box<"java/lang/Long", jlong, "valueOf", "longValue">> {};
template <typename Language>
struct Scalar<float, Language> : ScalarType<jfloat, Box<"java/lang/Float", jfloat, "valueOf", "floatValue">> {};
template <typename Language>
struct Scalar<double, Language> : ScalarType<jdouble, Box<"java/lang/Double", jdouble, "valueOf", "doubleValue">> {};
template <>
struct Scalar<std::uint8_t, Kotlin> : ScalarType<jbyte, Box<"kotlin/UByte", jbyte, "box-impl", "unbox-impl">> {};
template <>
struct Scalar<std::uint16_t, Kotlin> : ScalarType<jshort, Box<"kotlin/UShort", jshort, "box-impl", "unbox-impl">> {};
template <>
struct Scalar<std::uint32_t, Kotlin> : ScalarType<jint, Box<"kotlin/UInt", jint, "box-impl", "unbox-impl">> {};
template <>
struct Scalar<std::uint64_t, Kotlin> : ScalarType<jlong, Box<"kotlin/ULong", jlong, "box-impl", "unbox-impl">> {};
template <>
struct Scalar<std::uint8_t, Java> : Scalar<std::int16_t, Java> {};
template <>
struct Scalar<std::uint16_t, Java> : Scalar<std::int32_t, Java> {};
template <>
struct Scalar<std::uint32_t, Java> : Scalar<std::int64_t, Java> {};

template <typename T, typename Language>
concept ScalarOf = requires { typename Scalar<T, Language>::Boxed; };

template <typename T, typename Language>
    requires ScalarOf<T, Language>
struct Convert<T, Language> {
    using Value = T;
    using Direct = typename Scalar<T, Language>::Direct;
    using Boxed = typename Scalar<T, Language>::Boxed;

    static std::string descriptor(const Environment&) { return Primitive<Direct>::descriptor; }
    static std::string objectDescriptor(const Environment&) { return Boxed::type().descriptor(); }

    static T read(Environment&, Direct value) {
        if constexpr (std::same_as<T, bool>) {
            return value != JNI_FALSE;
        } else {
            if constexpr (sizeof(Direct) > sizeof(T)) {
                if (value < 0 || value > static_cast<Direct>(std::numeric_limits<T>::max())) {
                    Environment::refuse("A number is outside the range of its type");
                }
            }

            return static_cast<T>(value);
        }
    }

    static Direct write(Environment&, T value) { return static_cast<Direct>(value); }
    static T readObject(Environment& env, jobject value) { return read(env, Boxed::read(env, value)); }
    static Local<jobject> writeObject(Environment& env, T value) { return Boxed::write(env, write(env, value)); }
};

// Java holds every uint64 only in a BigInteger.
template <>
struct Convert<std::uint64_t, Java> : ConvertObject<Convert<std::uint64_t, Java>> {
    using Value = std::uint64_t;

    static std::string descriptor(const Environment&) { return "Ljava/math/BigInteger;"; }
    static std::uint64_t read(Environment& env, jobject value);
    static Local<jobject> write(Environment& env, std::uint64_t value);
};

template <typename Language>
struct Convert<std::string, Language> : ConvertObject<Convert<std::string, Language>> {
    using Value = std::string;

    static std::string descriptor(const Environment&) { return "Ljava/lang/String;"; }
    static std::string read(Environment& env, jobject value) { return Text::read(env, static_cast<jstring>(value)); }

    static Local<jobject> write(Environment& env, const std::string& value) {
        env.limits.bytes(value.size());
        detail::Text::require(value);
        return Text::write(env, value);
    }
};

// Bytes.
template <typename Language>
struct Convert<std::vector<std::uint8_t>, Language> : ConvertObject<Convert<std::vector<std::uint8_t>, Language>> {
    using Value = std::vector<std::uint8_t>;

    static std::string descriptor(const Environment&) { return "[B"; }

    static Value read(Environment& env, jobject value) {
        Environment::require(value);
        const auto array = static_cast<jbyteArray>(value);
        const auto size = env->GetArrayLength(array);
        env.limits.bytes(static_cast<std::uint64_t>(size));
        Value result(static_cast<std::size_t>(size));
        env->GetByteArrayRegion(array, 0, size, reinterpret_cast<jbyte*>(result.data()));
        env.check();
        return result;
    }

    static Local<jobject> write(Environment& env, const Value& value) {
        env.limits.bytes(value.size());
        const auto size = static_cast<jsize>(value.size());
        auto result = env.created(env->NewByteArray(size));
        env->SetByteArrayRegion(result.get(), 0, size, reinterpret_cast<const jbyte*>(value.data()));
        env.check();
        return result;
    }
};

}  // namespace polyglue::jni

#endif
