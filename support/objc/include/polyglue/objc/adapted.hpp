#pragma once

#import <Foundation/Foundation.h>

#include <polyglue/bridge/external.hpp>
#include <polyglue/objc/convert-values.hpp>
#include <polyglue/objc/convert.hpp>
#include <type_traits>

namespace polyglue::objc {

// An external type that an adapter of the app converts. Generated code derives from it, because its C++ type can be another one of the IDL. The adapter takes and gives an object, which is an NSNumber for a number.
template <typename T, typename Host, typename Value>
struct Adapted {
    using Type = T;
    using Object = Host;
    using Representation = Value;
};

template <typename T>
    requires requires { typename T::Representation; }
struct Convert<T> : ConvertObject<Convert<T>, typename T::Object*> {
    using Value = typename T::Type;
    using Item = Convert<typename T::Representation>;

    static Value read(id value, Limits& limits) {
        Values::require(value, [typename T::Object class]);
        NSError* error = nil;
        const id representation = T::toRepresentation(value, &error);
        require(representation, error);

        if constexpr (External<Value>) {
            return bridge::External<Value>::read(Item::readObject(representation, limits));
        } else {
            return Item::readObject(representation, limits);
        }
    }

    static typename T::Object* write(const Value& value, Limits& limits) {
        id representation = nil;

        if constexpr (External<Value>) {
            representation = Item::writeObject(bridge::External<Value>::write(value), limits);
        } else {
            representation = Item::writeObject(value, limits);
        }

        NSError* error = nil;
        typename T::Object* result = T::fromRepresentation(representation, &error);
        require(result, error);
        return result;
    }

   private:
    // An adapter returns nil for a value it refuses.
    static void require(id converted, NSError* error) {
        if (converted == nil) {
            throw detail::Failure::make(Status::ConversionFailed, "", "conversion", error == nil ? "The adapter refused a value" : error.localizedDescription.UTF8String);
        }
    }
};

}  // namespace polyglue::objc
