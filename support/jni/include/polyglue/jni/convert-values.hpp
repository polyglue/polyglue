#ifndef POLYGLUE_JNI_CONVERT_VALUES_HPP
#define POLYGLUE_JNI_CONVERT_VALUES_HPP

#include <jni.h>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <polyglue/bridge/enum.hpp>
#include <polyglue/bridge/external.hpp>
#include <polyglue/bridge/record.hpp>
#include <polyglue/jni/convert.hpp>
#include <polyglue/jni/slot.hpp>
#include <polyglue/limits.hpp>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

// A case of a variant can hold a deprecated type.
#include <polyglue/deprecated-begin.hpp>

namespace polyglue::jni {

// The language whose class a type uses, which another language can declare.
template <typename Type, typename Default>
struct LanguageOf {
    using Language = Default;
};

template <typename Type, typename Default>
    requires requires { typename Type::Language; }
struct LanguageOf<Type, Default> {
    using Language = typename Type::Language;
};

template <typename T>
concept External = requires { typename bridge::External<T>::Value; };

// The values of an enum in the order of the IDL, which its description names.
struct EnumValues {
    template <auto First, auto... Rest>
    static constexpr std::array<decltype(First), sizeof...(Rest) + 1> of(bridge::Values<First, Rest...>) noexcept {
        return {First, Rest...};
    }
};

// An enum is a constant of its class, in the order of the IDL.
template <typename T, typename Language>
    requires(std::is_enum_v<T> && !External<T>)
struct Convert<T, Language> : ConvertObject<Convert<T, Language>> {
    using Value = T;
    using Type = Class<T, Language>;
    static constexpr auto values = EnumValues::of(bridge::Enum<T>());

    static std::string descriptor(const Environment&) { return Type::type().descriptor(); }

    static T read(const Environment& env, jobject value) {
        static const ClassLookup type("java/lang/Enum");
        // clang-format off
        static const MethodLookup ordinal(type, "ordinal", [](const Environment&) { return std::string("()I"); });
        // clang-format on
        Environment::require(value);
        const auto index = env->CallIntMethod(value, ordinal.get(env));
        env.check();
        return values[static_cast<std::size_t>(index)];
    }

    static Local<jobject> write(const Environment& env, T value) { return write(env, value, std::make_index_sequence<Type::members.size()>()); }

   private:
    template <std::size_t... Index>
    static Local<jobject> write(const Environment& env, T value, std::index_sequence<Index...>) {
        Local<jobject> result;
        (void)((values[Index] == value && (result = constant<Index>(env), true)) || ...);

        if (!result) {
            Environment::refuse("A value is not a member of its enum");
        }

        return result;
    }

    template <std::size_t Index>
    static Local<jobject> constant(const Environment& env) {
        static const StaticFieldLookup field(Type::type(), Type::members[Index], descriptor);
        return env.created(env->GetStaticObjectField(Type::type().get(env).get(), field.get(env)));
    }
};

// Flags hold their bits.
template <typename T, typename Language>
    requires requires(T value) {
        { T::fromBits(std::uint32_t{}) } -> std::same_as<T>;
        value.bits();
    }
struct Convert<T, Language> : ConvertObject<Convert<T, Language>> {
    using Value = T;
    using Type = Class<T, Language>;

    static std::string descriptor(const Environment&) { return Type::type().descriptor(); }

    static T read(const Environment& env, jobject value) {
        // clang-format off
        static const FieldLookup bits(Type::type(), "rawValue", [](const Environment&) { return std::string("I"); });
        // clang-format on
        Environment::require(value);
        return T::fromBits(static_cast<std::uint32_t>(env->GetIntField(value, bits.get(env))));
    }

    static Local<jobject> write(const Environment& env, T value) {
        // clang-format off
        static const MethodLookup constructor(Type::type(), "<init>", [](const Environment&) { return std::string("(I)V"); });
        // clang-format on
        return env.created(env->NewObject(Type::type().get(env).get(), constructor.get(env), static_cast<jint>(value.bits())));
    }
};

template <typename T, typename Fields>
struct FieldTypes;

template <typename T, typename... Fields>
struct FieldTypes<T, std::tuple<Fields...>> {
    using Types = std::tuple<std::remove_cvref_t<decltype(std::declval<T&>().*std::declval<Fields>())>...>;
};

// The types of the fields of a record, which generated code names when C++ cannot tell them.
template <typename T, typename Type>
struct RecordTypes : FieldTypes<T, std::remove_cv_t<decltype(bridge::Record<T>::fields)>> {};

template <typename T, typename Type>
    requires requires { typename Type::Types; }
struct RecordTypes<T, Type> {
    using Types = typename Type::Types;
};

// A record is read from its fields and made by its constructor, both in the order of the IDL.
template <typename T, typename L>
    requires requires { bridge::Record<T>::fields; }
struct Convert<T, L> : ConvertObject<Convert<T, L>> {
    using Value = T;
    using Type = Class<T, L>;
    using Language = typename LanguageOf<Type, L>::Language;
    using Types = typename RecordTypes<T, Type>::Types;
    using Indexes = std::make_index_sequence<std::tuple_size_v<Types>>;

    static std::string descriptor(const Environment&) { return Type::type().descriptor(); }

    static T read(Environment& env, jobject value) {
        Environment::require(value);
        const detail::Limits::Nesting nesting(env.limits);
        return read(env, value, Indexes());
    }

    static Local<jobject> write(Environment& env, const T& value) {
        const detail::Limits::Nesting nesting(env.limits);
        return write(env, value, Indexes());
    }

   private:
    template <std::size_t Index>
    using Field = std::tuple_element_t<Index, Types>;

    // Braces read the fields in order.
    template <std::size_t... Index>
    static T read(Environment& env, jobject value, std::index_sequence<Index...>) {
        return T{Slot<Field<Index>, Language>::field(env, value, field<Index>().get(env))...};
    }

    template <std::size_t... Index>
    static Local<jobject> write(Environment& env, const T& value, std::index_sequence<Index...>) {
        using Values = Arguments<Language, Field<Index>...>;
        // clang-format off
        static const MethodLookup constructor(Type::type(), "<init>", [](const Environment& scope) { return "(" + Values::descriptors(scope) + ")V"; });
        // clang-format on
        const Values fields(env, value.*std::get<Index>(bridge::Record<T>::fields)...);
        return env.created(env->NewObjectA(Type::type().get(env).get(), constructor.get(env), fields.values()));
    }

    template <std::size_t Index>
    static const FieldLookup& field() {
        static const FieldLookup stored(Type::type(), Type::members[Index], Convert<Field<Index>, Language>::descriptor);
        return stored;
    }
};

template <typename T>
struct IsVariant : std::false_type {};

template <typename... Cases>
struct IsVariant<std::variant<Cases...>> : std::true_type {};

template <typename Case>
struct CaseType {
    using Type = void;
};

template <typename Case>
    requires requires(Case item) { item.value; }
struct CaseType<Case> {
    using Type = decltype(Case::value);
};

template <typename Cases>
struct CaseTypes;

template <typename... Cases>
struct CaseTypes<std::variant<Cases...>> {
    using Types = std::tuple<std::type_identity<typename CaseType<Cases>::Type>...>;
};

// The types of the values of the cases, wrapped because a case can have none.
template <typename T, typename Type>
struct VariantTypes : CaseTypes<decltype(T::value)> {};

template <typename T, typename Type>
    requires requires { typename Type::Types; }
struct VariantTypes<T, Type> {
    using Types = typename Type::Types;
};

// A variant has one class for each case, inside its own class.
template <typename T, typename L>
    requires IsVariant<decltype(T::value)>::value
struct Convert<T, L> : ConvertObject<Convert<T, L>> {
    using Value = T;
    using Type = Class<T, L>;
    using Language = typename LanguageOf<Type, L>::Language;
    using Types = typename VariantTypes<T, Type>::Types;
    using Cases = decltype(T::value);
    using Indexes = std::make_index_sequence<std::variant_size_v<Cases>>;

    static std::string descriptor(const Environment&) { return Type::type().descriptor(); }

    static T read(Environment& env, jobject value) {
        Environment::require(value);
        const detail::Limits::Nesting nesting(env.limits);
        return read(env, value, Indexes());
    }

    static Local<jobject> write(Environment& env, const T& value) {
        const detail::Limits::Nesting nesting(env.limits);
        return write(env, value, Indexes());
    }

   private:
    template <std::size_t Index>
    using Held = typename std::tuple_element_t<Index, Types>::type;

    template <std::size_t... Index>
    static T read(Environment& env, jobject value, std::index_sequence<Index...>) {
        std::optional<T> result;
        (void)((type<Index>().holds(env, value) && (result.emplace(T{readCase<Index>(env, value)}), true)) || ...);

        if (!result) {
            Environment::refuse("A value is not a case of its variant");
        }

        return std::move(*result);
    }

    template <std::size_t... Index>
    static Local<jobject> write(Environment& env, const T& value, std::index_sequence<Index...>) {
        Local<jobject> result;
        (void)((value.value.index() == Index && (result = writeCase<Index>(env, value), true)) || ...);
        return result;
    }

    template <std::size_t Index>
    static std::variant_alternative_t<Index, Cases> readCase(Environment& env, jobject value) {
        if constexpr (std::is_void_v<Held<Index>>) {
            return {};
        } else {
            static const FieldLookup field(type<Index>(), "value", Convert<Held<Index>, Language>::descriptor);
            return {Slot<Held<Index>, Language>::field(env, value, field.get(env))};
        }
    }

    template <std::size_t Index>
    static Local<jobject> writeCase(Environment& env, const T& value) {
        const auto& held = type<Index>();

        if constexpr (!std::is_void_v<Held<Index>>) {
            using Values = Arguments<Language, Held<Index>>;
            // clang-format off
            static const MethodLookup constructor(held, "<init>", [](const Environment& scope) { return "(" + Values::descriptors(scope) + ")V"; });
            // clang-format on
            const Values fields(env, std::get<Index>(value.value).value);
            return env.created(env->NewObjectA(held.get(env).get(), constructor.get(env), fields.values()));
        } else if constexpr (std::same_as<Language, Kotlin>) {
            // clang-format off
            static const StaticFieldLookup instance(held, "INSTANCE", [](const Environment&) { return type<Index>().descriptor(); });
            // clang-format on
            return env.created(env->GetStaticObjectField(held.get(env).get(), instance.get(env)));
        } else {
            // clang-format off
            static const MethodLookup constructor(held, "<init>", [](const Environment&) { return std::string("()V"); });
            // clang-format on
            return env.created(env->NewObject(held.get(env).get(), constructor.get(env)));
        }
    }

    template <std::size_t Index>
    static const ClassLookup& type() {
        static const ClassLookup stored(std::string(Type::name) + "$" + Type::members[Index]);
        return stored;
    }
};

// An external type without an adapter in this language is its representation.
template <External T, typename Language>
struct Convert<T, Language> : ConvertObject<Convert<T, Language>> {
    using Value = T;
    using Item = Convert<typename bridge::External<T>::Value, Language>;
    using Direct = typename Item::Direct;

    static std::string descriptor(const Environment& env) { return Item::descriptor(env); }
    static std::string objectDescriptor(const Environment& env) { return Item::objectDescriptor(env); }
    static T read(Environment& env, Direct value) { return bridge::External<T>::read(Item::read(env, value)); }
    static auto write(Environment& env, const T& value) { return Item::write(env, bridge::External<T>::write(value)); }
    static T readObject(Environment& env, jobject value) { return bridge::External<T>::read(Item::readObject(env, value)); }
    static Local<jobject> writeObject(Environment& env, const T& value) { return Item::writeObject(env, bridge::External<T>::write(value)); }
};

}  // namespace polyglue::jni

#include <polyglue/deprecated-end.hpp>

#endif
