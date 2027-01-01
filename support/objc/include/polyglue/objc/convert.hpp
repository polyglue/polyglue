#pragma once

#import <Foundation/Foundation.h>

#include <chrono>
#include <cstdint>
#include <polyglue/limits.hpp>
#include <polyglue/objc/times.hpp>
#include <polyglue/objc/values.hpp>
#include <polyglue/uuid.hpp>
#include <string>
#include <type_traits>
#include <vector>

namespace polyglue::objc {

using detail::Limits;

// How a C++ type crosses to Objective-C.
//
// Value is the C++ type and Type the one of a property, a parameter or a result. read checks a value of Objective-C, and write makes one. A collection, an optional value and a result hold objects only, which the functions with Object in their names convert.
template <typename T>
struct Convert;

// The object functions of a type that is always an object.
template <typename Self, typename Object>
struct ConvertObject {
    using Type = Object;

    static auto readObject(id value, Limits& limits) { return Self::read(value, limits); }
    static id writeObject(const auto& value, Limits& limits) { return Self::write(value, limits); }
};

template <typename T>
    requires std::is_arithmetic_v<T>
struct Convert<T> {
    using Value = T;
    using Type = std::conditional_t<std::is_same_v<T, bool>, BOOL, T>;

    static T read(Type value, Limits&) noexcept { return static_cast<T>(value); }
    static Type write(T value, Limits&) noexcept { return value; }
    static T readObject(id value, Limits&) { return Values::number<T>(value); }
    static id writeObject(T value, Limits&) { return @(value); }
};

template <>
struct Convert<std::string> : ConvertObject<Convert<std::string>, NSString*> {
    using Value = std::string;

    static std::string read(id value, Limits& limits) {
        auto text = Values::text(value);
        limits.bytes(text.size());
        return text;
    }

    static NSString* write(const std::string& value, Limits& limits) {
        limits.bytes(value.size());
        return Values::text(value);
    }
};

// Bytes.
template <>
struct Convert<std::vector<std::uint8_t>> : ConvertObject<Convert<std::vector<std::uint8_t>>, NSData*> {
    using Value = std::vector<std::uint8_t>;

    static Value read(id value, Limits& limits) {
        Values::require(value, [NSData class]);
        limits.bytes([static_cast<NSData*>(value) length]);
        return Values::bytes(value);
    }

    static NSData* write(const Value& value, Limits& limits) {
        limits.bytes(value.size());
        return Values::bytes(value);
    }
};

template <>
struct Convert<Uuid> : ConvertObject<Convert<Uuid>, NSUUID*> {
    using Value = Uuid;

    static Uuid read(id value, Limits&) { return Values::uuid(value); }
    static NSUUID* write(const Uuid& value, Limits&) { return Values::uuid(value); }
};

template <>
struct Convert<std::chrono::year_month_day> : ConvertObject<Convert<std::chrono::year_month_day>, NSDateComponents*> {
    using Value = std::chrono::year_month_day;

    static Value read(id value, Limits&) { return Times::date(value); }
    static NSDateComponents* write(Value value, Limits&) { return Times::date(value); }
};

template <>
struct Convert<std::chrono::microseconds> : ConvertObject<Convert<std::chrono::microseconds>, NSDateComponents*> {
    using Value = std::chrono::microseconds;

    static Value read(id value, Limits&) { return Times::time(value); }
    static NSDateComponents* write(Value value, Limits&) { return Times::time(value); }
};

template <>
struct Convert<Times::Timestamp> : ConvertObject<Convert<Times::Timestamp>, NSDate*> {
    using Value = Times::Timestamp;

    static Value read(id value, Limits&) { return Times::timestamp(value); }
    static NSDate* write(Value value, Limits&) { return Times::timestamp(value); }
};

template <>
struct Convert<std::chrono::nanoseconds> {
    using Value = std::chrono::nanoseconds;
    using Type = NSTimeInterval;

    static Value read(NSTimeInterval value, Limits&) { return Times::duration(value); }
    static NSTimeInterval write(Value value, Limits&) { return Times::duration(value); }
    static Value readObject(id value, Limits& limits) { return read(Values::number<double>(value), limits); }
    static id writeObject(Value value, Limits& limits) { return @(write(value, limits)); }
};

}  // namespace polyglue::objc
