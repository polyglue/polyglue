#ifndef POLYGLUE_JNI_SLOT_HPP
#define POLYGLUE_JNI_SLOT_HPP

#include <jni.h>

#include <array>
#include <cstddef>
#include <polyglue/jni/convert.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/primitive.hpp>
#include <polyglue/jni/result-check.hpp>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

namespace polyglue::jni {

// The place of a value in a method or a class: a parameter, a field or a result.
template <typename T, typename Language>
class Slot {
   public:
    using Converted = Convert<T, Language>;
    using Direct = typename Converted::Direct;
    using Value = typename Converted::Value;

    static Value field(Environment& env, jobject object, jfieldID id) { return read(env, (env.get()->*Primitive<Direct>::field)(object, id)); }

    static Value call(Environment& env, jobject object, jmethodID id, const jvalue* arguments) {
        const auto result = (env.get()->*Primitive<Direct>::call)(object, id, arguments);
        // The implementation can throw, and then it gave no result to check.
        env.check();
        // clang-format off
        return ResultCheck::run([&] { return read(env, result); });
        // clang-format on
    }

    static std::string descriptor(const Environment& env) { return Converted::descriptor(env); }

   private:
    static Value read(Environment& env, Direct value) {
        if constexpr (std::is_same_v<Direct, jobject>) {
            const auto owned = env.own(value);
            return Converted::read(env, owned.get());
        } else {
            env.check();
            return Converted::read(env, value);
        }
    }
};

template <typename Language>
class Slot<void, Language> {
   public:
    static void call(Environment& env, jobject object, jmethodID id, const jvalue* arguments) {
        env->CallVoidMethodA(object, id, arguments);
        env.check();
    }

    static std::string descriptor(const Environment&) { return "V"; }
};

// A lambda of Kotlin without a result returns Unit.
template <typename Language>
class Slot<Erased<void>, Language> {
   public:
    static void call(Environment& env, jobject object, jmethodID id, const jvalue* arguments) { (void)env.own(env->CallObjectMethodA(object, id, arguments)); }
    static std::string descriptor(const Environment&) { return "Ljava/lang/Object;"; }
};

// The arguments of one call into the JVM, which own the objects they made until it returns.
template <typename Language, typename... T>
class Arguments {
   public:
    // The last argument is an object the call adds itself, such as a continuation.
    explicit Arguments(Environment& env, const typename Convert<T, Language>::Value&... values) : storedWritten{Convert<T, Language>::write(env, values)...} { place(std::index_sequence_for<T...>()); }

    void add(jobject last) noexcept { storedValues[sizeof...(T)].l = last; }
    const jvalue* values() const noexcept { return storedValues.data(); }

    static std::string descriptors(const Environment& env) { return (std::string() + ... + Convert<T, Language>::descriptor(env)); }

   private:
    template <std::size_t... Index>
    void place(std::index_sequence<Index...>) noexcept {
        (put(storedValues[Index], std::get<Index>(storedWritten)), ...);
    }

    template <typename Written>
    static void put(jvalue& value, const Written& written) noexcept {
        if constexpr (requires { written.get(); }) {
            value.l = written.get();
        } else {
            value.*Primitive<Written>::argument = written;
        }
    }

    std::tuple<decltype(Convert<T, Language>::write(std::declval<Environment&>(), std::declval<const typename Convert<T, Language>::Value&>()))...> storedWritten;
    std::array<jvalue, sizeof...(T) + 1> storedValues{};
};

}  // namespace polyglue::jni

#endif
