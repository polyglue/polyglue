#pragma once

#import <Foundation/Foundation.h>
#import <polyglue/objc/result.h>

#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <polyglue/objc/convert-values.hpp>
#include <polyglue/result.hpp>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue::objc {

// Compares two properties of one type of the IDL. Every NaN is equal, +0 differs from -0, and two equal values have one hash.
template <typename T>
struct Same {
    // The class of an external type can be known by its name alone, so an object compares as an NSObject.
    static BOOL equal(id left, id right) { return left == right || [left isEqual:right]; }
    static NSUInteger hash(id value) { return [static_cast<NSObject*>(value) hash]; }

    template <typename Value>
        requires(!std::is_convertible_v<Value, id>)
    static BOOL equal(Value left, Value right) {
        return left == right;
    }

    template <typename Value>
        requires(!std::is_convertible_v<Value, id>)
    static NSUInteger hash(Value value) {
        return static_cast<NSUInteger>(value);
    }
};

// A case of a variant without a value.
template <>
struct Same<void> {
    static BOOL equal(std::nullptr_t, std::nullptr_t) { return YES; }
    static NSUInteger hash(std::nullptr_t) { return 0; }
};

// A collection can hold an object of another class, which only its own isEqual: compares.
template <typename Self, typename Object>
struct SameObject {
    static BOOL equal(id left, id right) {
        if ([left isKindOfClass:[Object class]] && [right isKindOfClass:[Object class]]) {
            return Self::same(left, right);
        }

        return left == right || [left isEqual:right];
    }
};

struct SameNumber : SameObject<SameNumber, NSNumber> {
    using SameObject::equal;

    static BOOL equal(double left, double right) { return word(left) == word(right); }
    static BOOL same(NSNumber* left, NSNumber* right) { return equal(left.doubleValue, right.doubleValue); }
    static NSUInteger hash(double value) { return static_cast<NSUInteger>(word(value) ^ word(value) >> 32); }
    static NSUInteger hash(NSNumber* value) { return value == nil ? 0 : hash(value.doubleValue); }

   private:
    static std::uint64_t word(double value) { return std::isnan(value) ? UINT64_MAX : std::bit_cast<std::uint64_t>(value); }
};

template <>
struct Same<double> : SameNumber {};

template <>
struct Same<float> : SameNumber {};

// Both zeros are the same duration, and adding one gives them one sign.
template <>
struct Same<std::chrono::nanoseconds> : SameObject<Same<std::chrono::nanoseconds>, NSNumber> {
    using SameObject::equal;

    static BOOL equal(NSTimeInterval left, NSTimeInterval right) { return left == right; }
    static BOOL same(NSNumber* left, NSNumber* right) { return equal(left.doubleValue, right.doubleValue); }
    static NSUInteger hash(NSTimeInterval value) { return SameNumber::hash(value + 0.0); }
    static NSUInteger hash(NSNumber* value) { return SameNumber::hash(value == nil ? nil : @(value.doubleValue + 0.0)); }
};

// Two NSDateComponents of one day can differ in a component that a date does not have.
template <typename T>
struct SameComponents : SameObject<SameComponents<T>, NSDateComponents> {
    static BOOL same(NSDateComponents* left, NSDateComponents* right) { return parts(left) == parts(right); }

    static NSUInteger hash(NSDateComponents* value) {
        const auto [first, second, third, fourth] = parts(value);
        return static_cast<NSUInteger>(((first * 61 + second) * 61 + third) * 31 + fourth);
    }

   private:
    static std::tuple<NSInteger, NSInteger, NSInteger, NSInteger> parts(NSDateComponents* value) {
        if constexpr (std::is_same_v<T, std::chrono::year_month_day>) {
            return {value.year, value.month, value.day, 0};
        } else {
            return {value.hour, part(value.minute), part(value.second), part(value.nanosecond)};
        }
    }

    static NSInteger part(NSInteger value) { return value == NSDateComponentUndefined ? 0 : value; }
};

template <>
struct Same<std::chrono::year_month_day> : SameComponents<std::chrono::year_month_day> {};

template <>
struct Same<std::chrono::microseconds> : SameComponents<std::chrono::microseconds> {};

// An absent value is nil, or NSNull inside a collection.
template <typename T>
struct Same<std::optional<T>> {
    static BOOL equal(id left, id right) { return present(left) && present(right) ? Same<T>::equal(left, right) : present(left) == present(right); }
    static NSUInteger hash(id value) { return present(value) ? Same<T>::hash(value) : 0; }

   private:
    static bool present(id value) { return value != nil && value != [NSNull null]; }
};

// A collection hashes its count, as Foundation does.
template <typename T>
struct Same<std::vector<T>> {
    static BOOL equal(id left, id right) {
        if constexpr (std::is_same_v<T, std::uint8_t>) {
            return left == right || [left isEqual:right];
        } else {
            NSArray* first = left;
            NSArray* second = right;

            if (first.count != second.count) {
                return NO;
            }

            for (NSUInteger index = 0; index < first.count; ++index) {
                if (!Same<T>::equal(first[index], second[index])) {
                    return NO;
                }
            }

            return YES;
        }
    }

    static NSUInteger hash(id value) { return std::is_same_v<T, std::uint8_t> ? [value hash] : [static_cast<NSArray*>(value) count]; }
};

template <typename T>
struct Same<List<T>> {
    static BOOL equal(id left, id right) { return [left isEqual:right]; }
    static NSUInteger hash(NSArray* value) { return value.count; }
};

template <typename K, typename T>
struct Same<std::map<K, T>> {
    static BOOL equal(NSDictionary* left, NSDictionary* right) {
        if (left.count != right.count) {
            return NO;
        }

        for (id key in left) {
            const id item = right[key];

            if (item == nil || !Same<T>::equal(left[key], item)) {
                return NO;
            }
        }

        return YES;
    }

    static NSUInteger hash(NSDictionary* value) { return value.count; }
};

template <typename T, typename E>
struct Same<Result<T, E>> {
    static BOOL equal(PolyGlueResult* left, PolyGlueResult* right) {
        if (left.isSuccess != right.isSuccess) {
            return NO;
        }

        if (!left.isSuccess) {
            return Same<E>::equal(left.error, right.error);
        }

        if constexpr (std::is_void_v<T>) {
            return YES;
        } else {
            return left.value == right.value || Same<T>::equal(left.value, right.value);
        }
    }

    static NSUInteger hash(PolyGlueResult* value) { return value.isSuccess ? 1 : 0; }
};

// Compares two records or two variants of one class by their content.
template <typename T>
class Equality {
   public:
    using Object = typename Bridged<T>::Object;

    static BOOL equal(Object* left, id object) {
        if (left == object) {
            return YES;
        }

        if (![object isKindOfClass:[Object class]]) {
            return NO;
        }

        Object* right = object;

        if constexpr (requires { bridge::Record<T>::fields; }) {
            return equal(left, right, std::make_index_sequence<std::tuple_size_v<Types>>());
        } else {
            return [left tag] == [right tag] && equal(left, right, std::make_index_sequence<std::tuple_size_v<Types>>());
        }
    }

    static NSUInteger hash(Object* value) { return hash(value, std::make_index_sequence<std::tuple_size_v<Types>>()); }

   private:
    template <typename Value>
    static auto types() {
        if constexpr (requires { bridge::Record<Value>::fields; }) {
            return std::type_identity<typename RecordTypes<Value>::Types>();
        } else {
            return std::type_identity<typename VariantTypes<Value>::Types>();
        }
    }

    using Types = typename decltype(types<T>())::type;

    template <typename Item>
    struct Unwrapped {
        using Type = Item;
    };

    template <typename Item>
    struct Unwrapped<std::type_identity<Item>> {
        using Type = Item;
    };

    template <std::size_t Index>
    using Field = Same<typename Unwrapped<std::tuple_element_t<Index, Types>>::Type>;

    // The value of a case that a variant does not hold is nil or zero, and so equal.
    template <std::size_t... Index>
    static BOOL equal(Object* left, Object* right, std::index_sequence<Index...>) {
        const auto first = Bridged<T>::fields(left);
        const auto second = Bridged<T>::fields(right);
        return (Field<Index>::equal(std::get<Index>(first), std::get<Index>(second)) && ...);
    }

    template <std::size_t... Index>
    static NSUInteger hash(Object* value, std::index_sequence<Index...>) {
        const auto fields = Bridged<T>::fields(value);
        NSUInteger result = 0;
        ((result = result * 31 + Field<Index>::hash(std::get<Index>(fields))), ...);
        return result;
    }
};

}  // namespace polyglue::objc
