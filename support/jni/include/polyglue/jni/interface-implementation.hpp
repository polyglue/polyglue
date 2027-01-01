#ifndef POLYGLUE_JNI_INTERFACE_IMPLEMENTATION_HPP
#define POLYGLUE_JNI_INTERFACE_IMPLEMENTATION_HPP

#include <atomic>
#include <memory>
#include <polyglue/bridge/interface.hpp>
#include <polyglue/jni/class.hpp>
#include <polyglue/jni/host.hpp>
#include <polyglue/jni/interface.hpp>
#include <polyglue/jni/machine.hpp>
#include <polyglue/jni/native.hpp>
#include <polyglue/object.hpp>
#include <string>
#include <type_traits>
#include <utility>

// An interface can extend a deprecated one.
#include <polyglue/deprecated-begin.hpp>

namespace polyglue::jni {

// The number the runtime gives each language.
template <typename Language>
inline constexpr std::uint32_t serviceLanguage = std::is_same_v<Language, Kotlin> ? abi::serviceLanguageKotlin : abi::serviceLanguageJava;

// The interfaces of one language that extend an interface.
template <typename Base, typename Language>
struct DerivedInterface {
    // An owner of an object that implements the derived interface, or an empty one.
    detail::Owner (*provide)(Environment& env, jobject object, jobject scope);
    // A proxy of the derived interface, or null when the object does not have it.
    Local<jobject> (*proxy)(Environment& env, const std::shared_ptr<Base>& object);
    const DerivedInterface* next = nullptr;

    static inline std::atomic<const DerivedInterface*> first{nullptr};
};

// What an interface is in one language. The generated file of the interface instantiates it.
template <typename T, typename Language>
class InterfaceBinding final : public InterfaceType<T> {
   public:
    using Type = Class<T, Language>;
    using Derived = DerivedInterface<T, Language>;

    static const InterfaceBinding& get() noexcept {
        static const InterfaceBinding stored;
        return stored;
    }

    abi::ServiceKey key() const noexcept override { return detail::Object<T>::key(); }

    detail::Owner provide(Environment& env, jobject object, jobject scope) const override {
        Environment::require(object);

        if (const auto* reference = Native::of<Reference<detail::Owner>>(env, object)) {
            return detail::Owner::retain(reference->token());
        }

        auto owner = implement(env, object, scope);

        if (!owner) {
            Environment::refuse("The object does not implement the interface, or its language cannot implement it");
        }

        return owner;
    }

    Local<jobject> service(Environment& env) const override { return proxy(env, detail::Object<T>::service(Machine::attachment())); }
    Local<jobject> open(Environment& env, abi::Token owner) const override { return write(env, detail::Object<T>::open(owner)); }

    std::string descriptor() const override { return Type::type().descriptor(); }
    std::shared_ptr<T> read(Environment& env, jobject object) const override { return detail::Object<T>::open(provide(env, object, nullptr).token()); }

    Local<jobject> write(Environment& env, const std::shared_ptr<T>& object) const override {
        const auto owner = detail::Object<T>::bind(object);
        const auto implementation = detail::Object<T>::implementation(owner.token());

        if (const auto* host = dynamic_cast<const HostIdentity*>(implementation.get()); host != nullptr && Type::type().holds(env, host->hostObject())) {
            return env.created(env->NewLocalRef(host->hostObject()));
        }

        return proxy(env, detail::Object<T>::open(owner.token()));
    }

    static Local<jobject> proxy(Environment& env, const std::shared_ptr<T>& object) {
        for (const auto* derived = Derived::first.load(std::memory_order_acquire); derived != nullptr; derived = derived->next) {
            if (auto result = derived->proxy(env, object)) {
                return result;
            }
        }

        static const ClassLookup type(Type::members[0]);
        static const MethodLookup constructor(type, "<init>", Native::constructorSignature);
        auto owner = detail::Object<T>::bind(object);
        Machine::hold(owner.token());
        return Native::wrap(env, type, constructor, std::make_unique<Reference<detail::Owner>>(std::move(owner), get()));
    }

    // Serves the object as the most derived interface it implements.
    static detail::Owner implement(Environment& env, jobject object, jobject scope) {
        for (const auto* derived = Derived::first.load(std::memory_order_acquire); derived != nullptr; derived = derived->next) {
            if (auto owner = derived->provide(env, object, scope)) {
                return owner;
            }
        }

        if constexpr (requires { typename Type::Host; }) {
            if (Type::type().holds(env, object)) {
                return detail::Object<T>::host(std::make_shared<typename Type::Host>(env, object, scope), Machine::attachment());
            }
        }

        return {};
    }

   private:
    InterfaceBinding() noexcept : InterfaceType<T>(serviceLanguage<Language>, Type::name, Type::members.size() > 1 ? Type::members[Type::members.size() - 1] : nullptr) { Interface<T, Language>::type = this; }

    // Adds the interface to the ones that extend its base.
    template <typename Base>
    static bool derive() noexcept {
        if constexpr (!std::is_void_v<Base>) {
            using Bases = DerivedInterface<Base, Language>;
            // clang-format off
            static Bases derived{implement, [](Environment& env, const std::shared_ptr<Base>& object) {
                const auto known = std::dynamic_pointer_cast<T>(object);
                return known ? proxy(env, known) : Local<jobject>();
            }};
            // clang-format on
            derived.next = Bases::first.load(std::memory_order_relaxed);

            while (!Bases::first.compare_exchange_weak(derived.next, &derived, std::memory_order_release, std::memory_order_relaxed)) {
            }
        }

        return true;
    }

    // Adds the interface to the generic functions and to its base while the app binary loads.
    static const bool known;
};

template <typename T, typename Language>
const bool InterfaceBinding<T, Language>::known = (InterfaceBinding::get(), derive<typename bridge::Interface<T>::Base>());

}  // namespace polyglue::jni

#include <polyglue/deprecated-end.hpp>

#endif
