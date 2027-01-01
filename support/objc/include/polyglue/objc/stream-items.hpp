#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/bridge.h>

#include <memory>
#include <polyglue/objc/convert.hpp>
#include <polyglue/value-size.hpp>
#include <utility>

namespace polyglue::objc {

// Converts the items of a stream, whose C++ type only generated code knows.
struct StreamItems {
    id (*read)(void* item);
    abi::Payload (*write)(id item);
};

template <typename T>
class TypedStreamItems {
   public:
    static constexpr StreamItems items() noexcept { return {read, write}; }

   private:
    using Value = typename Convert<T>::Value;

    static id read(void* item) {
        Limits limits;
        return Convert<T>::writeObject(*static_cast<const Value*>(item), limits);
    }

    static abi::Payload write(id item) {
        Limits limits;
        auto value = std::make_unique<Value>(Convert<T>::readObject(item, limits));
        const auto size = detail::ValueSize::of(*value);
        return {value.release(), destroy, size};
    }

    static void POLYGLUE_CALL destroy(void* value) noexcept { const std::unique_ptr<Value> owned(static_cast<Value*>(value)); }
};

}  // namespace polyglue::objc
