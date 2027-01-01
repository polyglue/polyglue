#pragma once

#import <Foundation/Foundation.h>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <polyglue/bridge/enum.hpp>
#include <polyglue/bridge/external.hpp>
#include <polyglue/bridge/record.hpp>
#include <polyglue/objc/bridged.hpp>
#include <polyglue/objc/convert.hpp>
#include <polyglue/objc/nominal.hpp>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

// A case of a variant can hold a deprecated type.
#include <polyglue/deprecated-begin.hpp>

namespace polyglue::objc {

template <typename T>
concept External = requires { typename bridge::External<T>::Value; };

template <typename T>
    requires(std::is_enum_v<T> && !External<T>)
struct Convert<T> {
    using Value = T;
    using Type = std::int32_t;

    static T read(std::int32_t value, Limits&) {
        if (!bridge::Enum<T>::contains(static_cast<T>(value))) {
            Failures::refuse("A value is not a member of its enum");
        }

        return static_cast<T>(value);
    }

    static Nominal write(T value, Limits& limits) { return Nominal(static_cast<std::int32_t>(read(static_cast<std::int32_t>(value), limits))); }
    static T readObject(id value, Limits& limits) { return read(Values::number<std::int32_t>(value), limits); }
    static id writeObject(T value, Limits& limits) { return @(static_cast<std::int32_t>(write(value, limits))); }
};

// Flags hold their bits.
template <typename T>
    requires requires(T value) {
        { T::fromBits(std::uint32_t{}) } -> std::same_as<T>;
        value.bits();
    }
struct Convert<T> {
    using Value = T;
    using Type = std::uint32_t;

    static T read(std::uint32_t value, Limits&) { return T::fromBits(value); }
    static std::uint32_t write(T value, Limits&) { return value.bits(); }
    static T readObject(id value, Limits& limits) { return read(Values::number<std::uint32_t>(value), limits); }
    static id writeObject(T value, Limits& limits) { return @(write(value, limits)); }
};

template <typename T, typename Fields>
struct FieldTypes;

template <typename T, typename... Fields>
struct FieldTypes<T, std::tuple<Fields...>> {
    using Types = std::tuple<std::remove_cvref_t<decltype(std::declval<T&>().*std::declval<Fields>())>...>;
};

// The types of the fields of a record, which generated code names when C++ cannot tell them.
template <typename T>
struct RecordTypes : FieldTypes<T, std::remove_cv_t<decltype(bridge::Record<T>::fields)>> {};

template <typename T>
    requires requires { typename Bridged<T>::Types; }
struct RecordTypes<T> {
    using Types = typename Bridged<T>::Types;
};

// A record is read from its properties and made by its initializer, both in the order of the IDL.
template <typename T>
    requires requires { bridge::Record<T>::fields; }
struct Convert<T> : ConvertObject<Convert<T>, typename Bridged<T>::Object*> {
    using Value = T;
    using Object = typename Bridged<T>::Object;
    using Types = typename RecordTypes<T>::Types;
    using Indexes = std::make_index_sequence<std::tuple_size_v<Types>>;

    static T read(id value, Limits& limits) {
        Values::require(value, [Object class]);
        const Limits::Nesting nesting(limits);
        return read(Bridged<T>::fields(value), limits, Indexes());
    }

    static Object* write(const T& value, Limits& limits) {
        const Limits::Nesting nesting(limits);
        return write(value, limits, Indexes());
    }

   private:
    template <std::size_t Index>
    using Field = Convert<std::tuple_element_t<Index, Types>>;

    // Braces read and write the fields in order.
    template <std::size_t... Index>
    static T read(const auto& fields, [[maybe_unused]] Limits& limits, std::index_sequence<Index...>) {
        return T{Field<Index>::read(std::get<Index>(fields), limits)...};
    }

    template <std::size_t... Index>
    static Object* write(const T& value, [[maybe_unused]] Limits& limits, std::index_sequence<Index...>) {
        const std::tuple<decltype(Field<Index>::write(value.*std::get<Index>(bridge::Record<T>::fields), limits))...> fields{Field<Index>::write(value.*std::get<Index>(bridge::Record<T>::fields), limits)...};
        return std::apply(Bridged<T>::make, fields);
    }
};

template <typename T>
struct IsVariant : std::false_type {};

template <typename... Cases>
struct IsVariant<std::variant<Cases...>> : std::true_type {};

template <typename Case>
struct CaseType {
    using Type = void;
};

template <typename Case>
    requires requires(Case item) { item.value; }
struct CaseType<Case> {
    using Type = decltype(Case::value);
};

template <typename Cases>
struct CaseTypes;

template <typename... Cases>
struct CaseTypes<std::variant<Cases...>> {
    using Types = std::tuple<std::type_identity<typename CaseType<Cases>::Type>...>;
};

// The types of the values of the cases, wrapped because a case can have none.
template <typename T>
struct VariantTypes : CaseTypes<decltype(T::value)> {};

template <typename T>
    requires requires { typename Bridged<T>::Types; }
struct VariantTypes<T> {
    using Types = typename Bridged<T>::Types;
};

// A variant has a tag, a property for the value of each case and a factory for each case, all in the order of the IDL.
template <typename T>
    requires IsVariant<decltype(T::value)>::value
struct Convert<T> : ConvertObject<Convert<T>, typename Bridged<T>::Object*> {
    using Value = T;
    using Object = typename Bridged<T>::Object;
    using Cases = decltype(T::value);
    using Indexes = std::make_index_sequence<std::variant_size_v<Cases>>;

    static T read(id value, Limits& limits) {
        Values::require(value, [Object class]);
        const Limits::Nesting nesting(limits);
        return read(value, limits, Indexes());
    }

    static Object* write(const T& value, Limits& limits) {
        const Limits::Nesting nesting(limits);
        return write(value, limits, Indexes());
    }

   private:
    template <std::size_t Index>
    using Held = typename std::tuple_element_t<Index, typename VariantTypes<T>::Types>::type;

    template <std::size_t... Index>
    static T read(Object* value, Limits& limits, std::index_sequence<Index...>) {
        std::optional<T> result;
        (void)((static_cast<std::size_t>([value tag]) == Index && (result.emplace(T{readCase<Index>(value, limits)}), true)) || ...);
        return std::move(*result);
    }

    template <std::size_t... Index>
    static Object* write(const T& value, Limits& limits, std::index_sequence<Index...>) {
        Object* result = nil;
        (void)((value.value.index() == Index && (result = writeCase<Index>(value, limits), true)) || ...);
        return result;
    }

    template <std::size_t Index>
    static std::variant_alternative_t<Index, Cases> readCase(Object* value, Limits& limits) {
        if constexpr (std::is_void_v<Held<Index>>) {
            return {};
        } else {
            return {Convert<Held<Index>>::read(std::get<Index>(Bridged<T>::fields(value)), limits)};
        }
    }

    template <std::size_t Index>
    static Object* writeCase(const T& value, Limits& limits) {
        if constexpr (std::is_void_v<Held<Index>>) {
            return std::get<Index>(Bridged<T>::cases)();
        } else {
            return std::get<Index>(Bridged<T>::cases)(Convert<Held<Index>>::write(std::get<Index>(value.value).value, limits));
        }
    }
};

// An external type without an adapter in Objective-C is its representation.
template <External T>
struct Convert<T> {
    using Value = T;
    using Item = Convert<typename bridge::External<T>::Value>;
    using Type = typename Item::Type;

    static T read(Type value, Limits& limits) { return bridge::External<T>::read(Item::read(value, limits)); }
    static auto write(const T& value, Limits& limits) { return Item::write(bridge::External<T>::write(value), limits); }
    static T readObject(id value, Limits& limits) { return bridge::External<T>::read(Item::readObject(value, limits)); }
    static id writeObject(const T& value, Limits& limits) { return Item::writeObject(bridge::External<T>::write(value), limits); }
};

}  // namespace polyglue::objc

#include <polyglue/deprecated-end.hpp>
