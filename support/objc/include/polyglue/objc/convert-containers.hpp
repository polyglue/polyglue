#pragma once

#import <Foundation/Foundation.h>
#import <polyglue/objc/result.h>

#include <cstdint>
#include <map>
#include <optional>
#include <polyglue/objc/bridged.hpp>
#include <polyglue/objc/convert.hpp>
#include <polyglue/result.hpp>
#include <set>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue::objc {

// A type of Objective-C that nil can stand for.
template <typename T>
concept ObjectType = std::is_convertible_v<T, id>;

// An absent value is nil, and NSNull inside a collection.
template <typename T>
struct Convert<std::optional<T>> {
    using Item = Convert<T>;
    using Value = std::optional<typename Item::Value>;
    using Type = std::conditional_t<ObjectType<typename Item::Type>, typename Item::Type, NSNumber*>;

    static Value read(id value, Limits& limits) { return value == nil ? Value() : Value(Item::readObject(value, limits)); }
    static Type write(const Value& value, Limits& limits) { return value ? Item::writeObject(*value, limits) : nil; }
    static Value readObject(id value, Limits& limits) { return read(value == [NSNull null] ? nil : value, limits); }
    static id writeObject(const Value& value, Limits& limits) { return write(value, limits) ?: [NSNull null]; }
};

template <typename T>
struct ConvertList : ConvertObject<ConvertList<T>, NSArray*> {
    using Item = Convert<T>;
    using Value = std::vector<typename Item::Value>;

    static Value read(id value, Limits& limits) {
        Values::require(value, [NSArray class]);
        NSArray* list = value;
        count(list.count, limits);
        Value result;
        result.reserve(list.count);

        for (id item in list) {
            result.push_back(Item::readObject(item, limits));
        }

        return result;
    }

    static NSArray* write(const Value& value, Limits& limits) {
        count(value.size(), limits);
        NSMutableArray* result = [NSMutableArray arrayWithCapacity:value.size()];

        for (const auto& item : value) {
            [result addObject:Item::writeObject(item, limits)];
        }

        return [result copy];
    }

   private:
    // Numbers are small, so only their size counts.
    static void count(std::uint64_t items, Limits& limits) {
        if constexpr (std::is_arithmetic_v<typename Item::Value>) {
            limits.numbers(items, sizeof(typename Item::Value));
        } else {
            limits.items(items, sizeof(typename Item::Value));
        }
    }
};

template <typename T>
struct Convert<std::vector<T>> : ConvertList<T> {};

template <typename T>
struct Convert<List<T>> : ConvertList<T> {};

template <typename T>
struct Convert<std::set<T>> : ConvertObject<Convert<std::set<T>>, NSSet*> {
    using Item = Convert<T>;
    using Value = std::set<typename Item::Value>;

    static Value read(id value, Limits& limits) {
        Values::require(value, [NSSet class]);
        NSSet* set = value;
        limits.items(set.count, sizeof(typename Item::Value));
        Value result;

        for (id item in set) {
            if (!result.insert(Item::readObject(item, limits)).second) {
                Failures::refuse("A set holds a value twice");
            }
        }

        return result;
    }

    static NSSet* write(const Value& value, Limits& limits) {
        limits.items(value.size(), sizeof(typename Item::Value));
        NSMutableSet* result = [NSMutableSet setWithCapacity:value.size()];

        for (const auto& item : value) {
            [result addObject:Item::writeObject(item, limits)];
        }

        return [result copy];
    }
};

template <typename K, typename T>
struct Convert<std::map<K, T>> : ConvertObject<Convert<std::map<K, T>>, NSDictionary*> {
    using Key = Convert<K>;
    using Item = Convert<T>;
    using Value = std::map<typename Key::Value, typename Item::Value>;

    static Value read(id value, Limits& limits) {
        Values::require(value, [NSDictionary class]);
        NSDictionary* map = value;
        limits.items(map.count, sizeof(typename Key::Value) + sizeof(typename Item::Value));
        Value result;

        for (id key in map) {
            auto name = Key::readObject(key, limits);

            if (!result.emplace(std::move(name), Item::readObject(map[key], limits)).second) {
                Failures::refuse("A map holds a key twice");
            }
        }

        return result;
    }

    static NSDictionary* write(const Value& value, Limits& limits) {
        limits.items(value.size(), sizeof(typename Key::Value) + sizeof(typename Item::Value));
        NSMutableDictionary* result = [NSMutableDictionary dictionaryWithCapacity:value.size()];

        for (const auto& [key, item] : value) {
            result[Key::writeObject(key, limits)] = Item::writeObject(item, limits);
        }

        return [result copy];
    }
};

template <typename T, typename E>
struct Convert<Result<T, E>> : ConvertObject<Convert<Result<T, E>>, PolyGlueResult*> {
    using Error = Convert<E>;

    template <typename Item>
    struct ValueOf {
        using Type = typename Convert<Item>::Value;
    };

    template <typename Item>
        requires std::is_void_v<Item>
    struct ValueOf<Item> {
        using Type = void;
    };

    using Value = Result<typename ValueOf<T>::Type, typename Error::Value>;

    static Value read(id value, Limits& limits) {
        Values::require(value, [PolyGlueResult class]);
        PolyGlueResult* result = value;

        if (!result.isSuccess) {
            return Value::failure(Error::readObject(result.error, limits));
        }

        if constexpr (std::is_void_v<T>) {
            return Value::success();
        } else {
            return Value::success(Convert<T>::readObject(result.value, limits));
        }
    }

    static PolyGlueResult* write(const Value& value, Limits& limits) {
        if (!value.isSuccess()) {
            return [PolyGlueResult failure:Error::writeObject(value.error(), limits)];
        }

        if constexpr (std::is_void_v<T>) {
            return [PolyGlueResult success:nil];
        } else {
            const id item = Convert<T>::writeObject(value.value(), limits);
            return [PolyGlueResult success:item == [NSNull null] ? nil : item];
        }
    }
};

}  // namespace polyglue::objc
