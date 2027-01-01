#pragma once

#import <Foundation/Foundation.h>

#include <cstdint>
#include <cstring>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/objc/convert.hpp>
#include <polyglue/objc/data-reference.hpp>
#include <span>

namespace polyglue::objc {

template <>
struct Convert<DataRef> : ConvertObject<Convert<DataRef>, PolyGlueData*> {
    using Value = DataRef;

    static DataRef read(id value, Limits&) {
        Values::require(value, [PolyGlueData class]);
        return detail::DataRefAbi::retain([static_cast<PolyGlueData*>(value) token]);
    }

    static PolyGlueData* write(const DataRef& value, Limits&) { return [[PolyGlueData alloc] initWithOwner:detail::DataOwner::retain(detail::DataRefAbi::token(value))]; }
};

// The bytes of an NSData that C++ uses during a call.
template <typename Byte, typename Object>
class Loan {
   public:
    Loan(Object* object, Byte* first) : storedObject(object), storedView(first, object.length) {}

    operator std::span<Byte>() const noexcept { return storedView; }

   private:
    Object* const storedObject;
    const std::span<Byte> storedView;
};

// An implementation can keep the NSData it receives, so it gets a copy of the bytes that C++ lends.
template <>
struct Convert<std::span<const std::uint8_t>> : ConvertObject<Convert<std::span<const std::uint8_t>>, NSData*> {
    using Value = std::span<const std::uint8_t>;

    static Loan<const std::uint8_t, NSData> read(id value, Limits&) {
        Values::require(value, [NSData class]);
        NSData* data = value;
        return {data, static_cast<const std::uint8_t*>(data.bytes)};
    }

    static NSData* write(Value value, Limits&) { return [NSData dataWithBytes:value.data() length:value.size()]; }
};

// The bytes that an implementation changes, which go back to C++ after its call.
class WrittenData {
   public:
    explicit WrittenData(std::span<std::uint8_t> target) : storedTarget(target), storedData([NSMutableData dataWithBytes:target.data() length:target.size()]) {}

    operator NSMutableData*() const noexcept { return storedData; }

    void finish() const {
        if (storedData.length != storedTarget.size()) {
            Failures::refuse("An implementation changed the length of the bytes it writes");
        }

        if (!storedTarget.empty()) {
            std::memcpy(storedTarget.data(), storedData.bytes, storedTarget.size());
        }
    }

   private:
    const std::span<std::uint8_t> storedTarget;
    NSMutableData* const storedData;
};

template <>
struct Convert<std::span<std::uint8_t>> : ConvertObject<Convert<std::span<std::uint8_t>>, NSMutableData*> {
    using Value = std::span<std::uint8_t>;

    static Loan<std::uint8_t, NSMutableData> read(id value, Limits&) {
        Values::require(value, [NSMutableData class]);
        NSMutableData* data = value;
        return {data, static_cast<std::uint8_t*>(data.mutableBytes)};
    }

    static WrittenData write(Value value, Limits&) { return WrittenData(value); }
};

}  // namespace polyglue::objc
