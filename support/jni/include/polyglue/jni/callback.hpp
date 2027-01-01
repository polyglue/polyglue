#ifndef POLYGLUE_JNI_CALLBACK_HPP
#define POLYGLUE_JNI_CALLBACK_HPP

#include <jni.h>

#include <functional>
#include <memory>
#include <polyglue/async-callback.hpp>
#include <polyglue/bridge/callback-call.hpp>
#include <polyglue/bridge/callback.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/jni/class.hpp>
#include <polyglue/jni/convert.hpp>
#include <polyglue/jni/function.hpp>
#include <polyglue/jni/global.hpp>
#include <polyglue/jni/handle.hpp>
#include <polyglue/jni/invocation.hpp>
#include <polyglue/jni/machine.hpp>
#include <polyglue/jni/work.hpp>
#include <string>
#include <type_traits>
#include <utility>

namespace polyglue::jni {

// A lambda of Kotlin takes and returns objects, and the method of a Java callback has the types of its declaration.
template <typename Language, typename T>
using CallbackItem = std::conditional_t<std::is_same_v<Language, Kotlin>, Erased<T>, T>;

template <typename Language, typename Signature>
struct CallbackSignature;

template <typename Language, typename R, typename... T>
struct CallbackSignature<Language, R(T...)> {
    using Type = CallbackItem<Language, R>(CallbackItem<Language, T>...);
};

// The function of the JVM behind a callback, which the copies of the callback share.
template <typename Type, typename Language, typename Signature>
class Target {
   public:
    explicit Target(std::shared_ptr<const Global> function) : storedFunction(std::move(function)) {}

    template <typename... Values>
    auto call(const char*, const Values&... values) const {
        static const MethodLookup method(Type::type(), "invoke", Invocation<Language, Signature>::descriptor);
        return Invocation<Language, Signature>::call(storedFunction->get(), method, values...);
    }

    template <typename Completion, typename Scope, typename... Values>
    void start(const char*, Completion completion, Scope scope, const Values&... values) const {
        // clang-format off
        static const MethodLookup method(Type::type(), "invoke", [](const Environment& env) { return Invocation<Language, Signature>::asyncDescriptor(env, Language::callbackContinuation); });
        // clang-format on
        const Thread thread;
        Environment env(thread.require());
        Work::run<Language>(env, std::make_unique<PendingWork<Language, Signature>>(storedFunction, method, std::move(completion), std::move(scope), values...), nullptr);
    }

   private:
    std::shared_ptr<const Global> storedFunction;
};

// What one language knows of a callback of the IDL: its name there, its C++ type, the class of its functions, the class that stands for a function of another language, and the positions of the callbacks that it may keep. Generated code derives from it, because two callbacks can have one C++ type.
template <typename Owner, bridge::Name Identity, typename Function, bridge::Name Type, bridge::Name Proxy, std::size_t... Kept>
struct Callback : Names<Type, Proxy> {
    using Language = Owner;
    using Call = bridge::CallbackCall<Identity, Function, Kept...>;
    using Signature = typename Call::Signature;
};

// The class of a Kotlin function returns a signed number or a bool as an object, because it overrides a function that returns any type. An unsigned number stays as it is.
template <typename Language, typename Signature>
struct NativeSignature {
    using Type = Signature;
};

template <typename R, typename... T>
    requires(ScalarOf<R, Kotlin> && (std::is_signed_v<R> || std::is_same_v<R, bool>))
struct NativeSignature<Kotlin, R(T...)> {
    using Type = Erased<R>(T...);
};

// The native function of a callback that another language implements.
template <typename Type>
using CallbackFunction = Function<typename Type::Language, typename Type::Call, typename NativeSignature<typename Type::Language, typename Type::Signature>::Type>;

// Converts a callback, whose generated type is T.
template <typename T, typename Language>
    requires requires { typename T::Call::Signature; }
struct Convert<T, Language> : ConvertObject<Convert<T, Language>> {
    template <typename Function>
    struct FunctionOf;

    template <bridge::Name Identity, typename Function, std::size_t... Kept>
    struct FunctionOf<bridge::CallbackCall<Identity, Function, Kept...>> {
        using Type = Function;
    };

    using Value = typename FunctionOf<typename T::Call>::Type;
    using Callbacks = bridge::Callback<Value>;

    static std::string descriptor(const Environment&) { return T::type().descriptor(); }

    static Value read(Environment& env, jobject value) {
        Environment::require(value);

        if (const auto* known = Native::of<Handle<detail::Owner>>(env, value)) {
            return Callbacks::open(known->token());
        }

        if (!T::type().holds(env, value)) {
            Environment::refuse("A value is not a function of its callback");
        }

        using Items = typename CallbackSignature<Language, typename T::Signature>::Type;
        const auto owner = Callbacks::host(T::Call::wrap(Target<T, Language, Items>(std::make_shared<const Global>(env, value))), Machine::attachment());
        return Callbacks::open(owner.token());
    }

    static Local<jobject> write(Environment& env, const Value& value) {
        static const ClassLookup type(T::members[0]);
        static const MethodLookup constructor(type, "<init>", Native::constructorSignature);
        auto owner = Callbacks::bind(value);
        Machine::hold(owner.token());
        return Native::wrap(env, type, constructor, std::make_unique<Handle<detail::Owner>>(std::move(owner)));
    }
};

}  // namespace polyglue::jni

#endif
