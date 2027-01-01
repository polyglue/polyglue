#ifndef POLYGLUE_BRIDGE_OBJECT_HPP
#define POLYGLUE_BRIDGE_OBJECT_HPP

#include <polyglue/abi.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <polyglue/bridge/interface-table.hpp>
#include <polyglue/bridge/pin.hpp>
#include <polyglue/host-object.hpp>
#include <polyglue/object.hpp>
#include <polyglue/provider-proxy.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/service.h>
#include <type_traits>
#include <utility>

// An interface can extend a deprecated one.
#include <polyglue/deprecated-begin.hpp>

namespace polyglue::bridge {

// The interfaces of the program that extend an interface. Each one adds itself while the program loads.
template <typename Base>
struct Derived {
    // An owner that serves the object as the derived interface, or an empty one when the object does not have it.
    detail::Owner (*bind)(const std::shared_ptr<Base>& object);
    const Derived* next = nullptr;

    static inline std::atomic<const Derived*> first{nullptr};
};

// The provider of one object, which serves its interface and every interface that one extends.
template <typename T>
class ObjectProvider {
   public:
    static detail::Owner create(std::shared_ptr<T> object, abi::Token scope) {
        static const auto views = ancestors<typename Interface<T>::Base>();
        auto holder = std::make_unique<std::shared_ptr<T>>(std::move(object));
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, Interface<T>::contract.id, &table<T>()->header, holder.get(), ObjectProvider::destroy, static_cast<std::uint32_t>(views.size()), views.data()};
        abi::Token owner{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_provider_create(scope, &descriptor, &owner, runtime.details()));
        (void)holder.release();
        return detail::Owner(owner);
    }

    static std::shared_ptr<T> proxy(detail::Owner owner, abi::Token attachment) { return std::make_shared<typename Interface<T>::Proxy>(std::move(owner), attachment); }

   private:
    template <typename View>
    static std::shared_ptr<View> openAs(void* cookie) {
        return *static_cast<const std::shared_ptr<T>*>(cookie);
    }

    template <typename View>
    static std::shared_ptr<View> proxyAs(detail::Owner owner, abi::Token attachment) {
        return proxy(std::move(owner), attachment);
    }

    static void POLYGLUE_CALL destroy(void* cookie) noexcept { const std::unique_ptr<std::shared_ptr<T>> owned(static_cast<std::shared_ptr<T>*>(cookie)); }

    template <typename View>
    static const InterfaceTable<View>* table() {
        static constexpr InterfaceTable<View> functions{{abi::abiVersion, sizeof(InterfaceTable<View>)}, openAs<View>, proxyAs<View>};
        return &functions;
    }

    template <typename View, typename... Rest>
    static auto ancestors() {
        if constexpr (std::is_void_v<View>) {
            return std::array<abi::ProviderView, sizeof...(Rest)>{abi::ProviderView{Interface<Rest>::contract.id, &table<Rest>()->header}...};
        } else {
            return ancestors<typename Interface<View>::Base, Rest..., View>();
        }
    }
};

// Adds an interface to the ones that extend its base.
template <typename T, typename Base>
class Derivation {
   public:
    static bool add() noexcept {
        static Derived<Base> derived{Derivation::bind, Derived<Base>::first.load(std::memory_order_relaxed)};

        while (!Derived<Base>::first.compare_exchange_weak(derived.next, &derived, std::memory_order_release, std::memory_order_relaxed)) {
        }

        return true;
    }

   private:
    static detail::Owner bind(const std::shared_ptr<Base>& object) {
        const auto derived = std::dynamic_pointer_cast<T>(object);
        return derived ? detail::Object<T>::bind(derived) : detail::Owner();
    }
};

template <typename T>
class Derivation<T, void> {
   public:
    static bool add() noexcept { return false; }
};

}  // namespace polyglue::bridge

namespace polyglue::detail {

template <typename T>
std::shared_ptr<T> Object<T>::open(abi::Token owner) {
    const bridge::Pin<bridge::InterfaceTable<T>> pin(owner, bridge::Interface<T>::contract.id);
    auto object = pin.table().open(pin.cookie());

    // An implementation of another language stays behind the runtime, which keeps its rules for every call.
    return dynamic_cast<const HostObject*>(object.get()) == nullptr ? std::move(object) : pin.table().proxy(Owner::retain(owner), Runtime::attachment());
}

template <typename T>
std::shared_ptr<T> Object<T>::implementation(abi::Token owner) {
    const bridge::Pin<bridge::InterfaceTable<T>> pin(owner, bridge::Interface<T>::contract.id);
    return pin.table().open(pin.cookie());
}

template <typename T>
Owner Object<T>::bind(const std::shared_ptr<T>& object) {
    if (!object) {
        throw RuntimeError(Status::InvalidArgument);
    }

    if (const auto* proxy = dynamic_cast<const ProviderProxy*>(object.get())) {
        return Owner::retain(proxy->token());
    }

    for (const auto* derived = bridge::Derived<T>::first.load(std::memory_order_acquire); derived != nullptr; derived = derived->next) {
        if (auto owner = derived->bind(object)) {
            return owner;
        }
    }

    return host(object, Runtime::attachment());
}

template <typename T>
Owner Object<T>::host(std::shared_ptr<T> implementation, abi::Token attachment) {
    return bridge::ObjectProvider<T>::create(std::move(implementation), attachment);
}

template <typename T>
std::shared_ptr<T> Object<T>::reference(Owner owner, abi::Token attachment) {
    const bridge::Pin<bridge::InterfaceTable<T>> pin(owner.token(), bridge::Interface<T>::contract.id);
    return pin.table().proxy(std::move(owner), attachment);
}

template <typename T>
std::shared_ptr<T> Object<T>::service(abi::Token attachment) {
    abi::Token service{};
    RuntimeCall runtime;
    runtime.require(polyglue_service_get(key(), &service, runtime.details()));
    Owner owner(service);

    // Only a call creates a missing implementation, so an empty slot is known by its own interface.
    std::uint8_t present = 0;
    runtime.require(polyglue_service_contains(key(), &present, runtime.details()));

    if (present != 0) {
        try {
            return reference(Owner::retain(service), attachment);
        } catch (const RuntimeError&) {
            // The implementation left its slot meanwhile.
        }
    }

    return bridge::ObjectProvider<T>::proxy(std::move(owner), attachment);
}

template <typename T>
abi::ServiceKey Object<T>::key() noexcept {
    constexpr auto name = bridge::Interface<T>::name;
    return {{reinterpret_cast<const std::uint8_t*>(name.data()), name.size()}, bridge::Interface<T>::contract.id, sizeof(bridge::InterfaceTable<T>)};
}

template <typename T>
const bool Object<T>::derives = bridge::Derivation<T, typename bridge::Interface<T>::Base>::add();

}  // namespace polyglue::detail

#include <polyglue/deprecated-end.hpp>

#endif
