#pragma once

#import <Foundation/Foundation.h>

#include <atomic>
#include <memory>
#include <polyglue/bridge/declaration.hpp>
#include <polyglue/bridge/interface.hpp>
#include <polyglue/objc/attachment.hpp>
#include <polyglue/objc/bridged.hpp>
#include <polyglue/objc/host-calls.hpp>
#include <polyglue/objc/host.hpp>
#include <polyglue/objc/interface.hpp>
#include <polyglue/objc/object-reference.hpp>
#include <polyglue/object.hpp>
#include <type_traits>
#include <utility>

// An interface can extend a deprecated one.
#include <polyglue/deprecated-begin.hpp>

namespace polyglue::objc {

// The interfaces of the app binary that extend an interface.
template <typename Base>
struct DerivedInterface {
    // An owner of an object that implements the derived interface, or an empty one.
    detail::Owner (*implement)(id object);
    // A reference with the derived interface, or nil when the object does not have it.
    id (*reference)(const std::shared_ptr<Base>& object);
    const DerivedInterface* next = nullptr;

    static inline std::atomic<const DerivedInterface*> first{nullptr};
};

// What an interface is in Objective-C. The generated file of the interface instantiates it.
template <typename T>
class InterfaceBinding final : public InterfaceType<T> {
   public:
    using Type = Bridged<T>;
    using Derived = DerivedInterface<T>;

    static const InterfaceBinding& get() noexcept {
        static const InterfaceBinding stored;
        return stored;
    }

    id type() const override { return Type::type(); }
    abi::ServiceKey key() const noexcept override { return detail::Object<T>::key(); }

    detail::Owner provide(id object) const override {
        if ([object conformsToProtocol:@protocol(PolyGlueObject)]) {
            return detail::Owner::retain([static_cast<id<PolyGlueObject>>(object) token]);
        }

        auto owner = implement(object);

        if (!owner) {
            Failures::refuse(object == nil ? "An object is nil" : "The object does not implement the interface, or Objective-C cannot implement it");
        }

        return owner;
    }

    id service() const override { return reference(detail::Object<T>::service(Attachment::token())); }
    id open(abi::Token owner) const override { return write(detail::Object<T>::open(owner)); }
    std::shared_ptr<T> read(id object) const override { return detail::Object<T>::open(provide(object).token()); }

    id write(const std::shared_ptr<T>& object) const override {
        const auto owner = detail::Object<T>::bind(object);
        const auto implementation = detail::Object<T>::implementation(owner.token());

        if (const auto* host = dynamic_cast<const HostCalls*>(implementation.get()); host != nullptr && holds(host->object())) {
            return host->object();
        }

        return reference(detail::Object<T>::open(owner.token()));
    }

    static id reference(const std::shared_ptr<T>& object) {
        for (const auto* derived = Derived::first.load(std::memory_order_acquire); derived != nullptr; derived = derived->next) {
            if (id result = derived->reference(object)) {
                return result;
            }
        }

        auto owner = detail::Object<T>::bind(object);
        Attachment::hold(owner.token());
        return [[typename Type::Reference alloc] initWithOwner:std::move(owner) binding:get()];
    }

    // Serves the object as the most derived interface it implements.
    static detail::Owner implement(id object) {
        for (const auto* derived = Derived::first.load(std::memory_order_acquire); derived != nullptr; derived = derived->next) {
            if (auto owner = derived->implement(object)) {
                return owner;
            }
        }

        if constexpr (requires { typename Type::Host; }) {
            if (holds(object)) {
                return detail::Object<T>::host(std::make_shared<typename Type::Host>(object), Attachment::token());
            }
        }

        return {};
    }

   private:
    InterfaceBinding() noexcept {
        Interface<T>::type = this;

        if constexpr (requires { Type::implementation; }) {
            Binding::bindCreator();
            static const bridge::Declaration<T> declaration(abi::serviceLanguageObjc, Type::implementation);
        }
    }

    // Only an interface that Objective-C implements is a protocol.
    static bool holds(id object) {
        if constexpr (requires { typename Type::Host; }) {
            return [object conformsToProtocol:Type::type()];
        } else {
            return false;
        }
    }

    // Adds the interface to the ones that extend its base.
    template <typename Base>
    static bool derive() noexcept {
        if constexpr (!std::is_void_v<Base>) {
            using Bases = DerivedInterface<Base>;
            // clang-format off
            static Bases derived{implement, [](const std::shared_ptr<Base> &object) -> id {
                const auto known = std::dynamic_pointer_cast<T>(object);
                return known ? reference(known) : nil;
            }};
            // clang-format on
            derived.next = Bases::first.load(std::memory_order_relaxed);

            while (!Bases::first.compare_exchange_weak(derived.next, &derived, std::memory_order_release, std::memory_order_relaxed)) {
            }
        }

        return true;
    }

    // Makes the interface known while the app binary loads.
    static const bool known;
};

template <typename T>
const bool InterfaceBinding<T>::known = (InterfaceBinding::get(), derive<typename bridge::Interface<T>::Base>());

}  // namespace polyglue::objc

#include <polyglue/deprecated-end.hpp>
