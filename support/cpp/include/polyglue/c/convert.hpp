#ifndef POLYGLUE_C_CONVERT_HPP
#define POLYGLUE_C_CONVERT_HPP

#include <polyglue/bridge.h>
#include <polyglue/data.h>
#include <polyglue/time.h>
#include <polyglue/uuid.h>
#include <polyglue/value.h>

#include <algorithm>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/async-callback.hpp>
#include <polyglue/bridge/callback.hpp>
#include <polyglue/bridge/enum.hpp>
#include <polyglue/bridge/external.hpp>
#include <polyglue/bridge/record.hpp>
#include <polyglue/c/memory.hpp>
#include <polyglue/c/shape.hpp>
#include <polyglue/data-ref-abi.hpp>
#include <polyglue/data-ref.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/limits.hpp>
#include <polyglue/object.hpp>
#include <polyglue/result.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/stream-abi.hpp>
#include <polyglue/stream-source.hpp>
#include <polyglue/text.hpp>
#include <polyglue/uuid.hpp>
#include <polyglue/weak-ref-abi.hpp>
#include <polyglue/weak-ref.hpp>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace polyglue::c {

using detail::Limits;

// How a C++ type crosses to C: its C type, a read that checks and copies a borrowed C value, and a view that borrows from a C++ value and the memory of its call.
template <typename T>
struct Convert;

template <typename T>
using View = typename Convert<T>::View;

class Check {
   public:
    static void require(bool condition) {
        if (!condition) {
            throw RuntimeError(Status::InvalidArgument);
        }
    }

    // The call would lose a reference that its output still holds.
    static void empty(const polyglue_token* output) {
        require(output != nullptr);

        if (!polyglue_provider_is_empty(*output)) {
            throw detail::Failure::make(Status::InvalidArgument, "", "call", "The output token is not empty. Release what it holds and set it to POLYGLUE_TOKEN_INIT before the call");
        }
    }

    // A pointer to items of the given type, which C gives without a type.
    template <typename Item>
    static const Item* items(const void* data, std::uint64_t count, Limits& limits) {
        limits.items(count, sizeof(Item));
        return block<Item>(data, count);
    }

    template <typename Item>
    static const Item* block(const void* data, std::uint64_t count) {
        require(count == 0 || (data != nullptr && reinterpret_cast<std::uintptr_t>(data) % alignof(Item) == 0));
        return static_cast<const Item*>(data);
    }
};

template <typename T>
    requires std::is_arithmetic_v<T>
struct Convert<T> {
    using View = T;
    static constexpr auto shape = Shape::plain;

    static T read(T value, Limits&) noexcept { return value; }
    static T view(T value, Memory&) noexcept { return value; }
};

template <>
struct Convert<bool> {
    using View = std::uint8_t;
    static constexpr auto shape = Shape::plain;

    static bool read(std::uint8_t value, Limits&) {
        Check::require(value <= 1);
        return value != 0;
    }

    static std::uint8_t view(bool value, Memory&) noexcept { return value ? 1 : 0; }
};

template <typename T>
    requires std::is_enum_v<T>
struct Convert<T> {
    using View = std::int32_t;
    static constexpr auto shape = Shape::plain;

    static T read(std::int32_t value, Limits&) {
        Check::require(bridge::Enum<T>::contains(static_cast<T>(value)));
        return static_cast<T>(value);
    }

    static std::int32_t view(T value, Memory&) {
        Check::require(bridge::Enum<T>::contains(value));
        return static_cast<std::int32_t>(value);
    }
};

// Flags.
template <typename T>
    requires requires(T value) {
        { T::fromBits(std::uint32_t{}) } -> std::same_as<T>;
        value.bits();
    }
struct Convert<T> {
    using View = std::uint32_t;
    static constexpr auto shape = Shape::plain;

    static T read(std::uint32_t value, Limits&) { return T::fromBits(value); }
    static std::uint32_t view(T value, Memory&) noexcept { return value.bits(); }
};

template <>
struct Convert<std::string> {
    using View = polyglue_bytes_view;
    static constexpr auto shape = Shape::borrowed;

    static std::string read(polyglue_bytes_view value, Limits& limits) {
        limits.bytes(value.size);
        Check::require(value.size == 0 || value.data != nullptr);
        const std::string_view text(reinterpret_cast<const char*>(value.data), static_cast<std::size_t>(value.size));
        detail::Text::require(text);
        return std::string(text);
    }

    static polyglue_bytes_view view(const std::string& value, Memory& memory) {
        memory.limits.bytes(value.size());
        detail::Text::require(value);
        return {reinterpret_cast<const std::uint8_t*>(value.data()), value.size()};
    }
};

template <>
struct Convert<std::vector<std::uint8_t>> {
    using View = polyglue_bytes_view;
    static constexpr auto shape = Shape::borrowed;

    static std::vector<std::uint8_t> read(polyglue_bytes_view value, Limits& limits) {
        limits.bytes(value.size);
        Check::require(value.size == 0 || value.data != nullptr);
        return {value.data, value.data + value.size};
    }

    static polyglue_bytes_view view(const std::vector<std::uint8_t>& value, Memory& memory) {
        memory.limits.bytes(value.size());
        return {value.data(), value.size()};
    }
};

template <>
struct Convert<std::chrono::year_month_day> {
    using View = polyglue_date;
    static constexpr auto shape = Shape::plain;

    static std::chrono::year_month_day read(polyglue_date value, Limits&) {
        Check::require(value >= POLYGLUE_DATE_MIN && value <= POLYGLUE_DATE_MAX);
        return std::chrono::sys_days(std::chrono::days(value));
    }

    static polyglue_date view(std::chrono::year_month_day value, Memory&) {
        Check::require(value.ok());
        const polyglue_date days = std::chrono::sys_days(value).time_since_epoch().count();
        Check::require(days >= POLYGLUE_DATE_MIN && days <= POLYGLUE_DATE_MAX);
        return days;
    }
};

// A time of day.
template <>
struct Convert<std::chrono::microseconds> {
    using View = polyglue_time;
    static constexpr auto shape = Shape::plain;

    static std::chrono::microseconds read(polyglue_time value, Limits&) {
        Check::require(value >= 0 && value <= POLYGLUE_TIME_MAX);
        return std::chrono::microseconds(value);
    }

    static polyglue_time view(std::chrono::microseconds value, Memory&) {
        Check::require(value.count() >= 0 && value.count() <= POLYGLUE_TIME_MAX);
        return value.count();
    }
};

template <>
struct Convert<std::chrono::sys_time<std::chrono::microseconds>> {
    using Value = std::chrono::sys_time<std::chrono::microseconds>;
    using View = polyglue_timestamp;
    static constexpr auto shape = Shape::plain;

    static Value read(polyglue_timestamp value, Limits&) noexcept { return Value(std::chrono::microseconds(value)); }
    static polyglue_timestamp view(Value value, Memory&) noexcept { return value.time_since_epoch().count(); }
};

template <>
struct Convert<std::chrono::nanoseconds> {
    using View = polyglue_duration;
    static constexpr auto shape = Shape::plain;

    static std::chrono::nanoseconds read(polyglue_duration value, Limits&) noexcept { return std::chrono::nanoseconds(value); }
    static polyglue_duration view(std::chrono::nanoseconds value, Memory&) noexcept { return value.count(); }
};

template <>
struct Convert<Uuid> {
    using View = polyglue_uuid;
    static constexpr auto shape = Shape::plain;

    static Uuid read(const polyglue_uuid& value, Limits&) noexcept {
        Uuid::Bytes bytes{};
        std::ranges::copy(value.bytes, bytes.begin());
        return Uuid(bytes);
    }

    static polyglue_uuid view(const Uuid& value, Memory&) noexcept {
        polyglue_uuid result{};
        std::ranges::copy(value.bytes(), result.bytes);
        return result;
    }
};

template <>
struct Convert<std::span<const std::uint8_t>> {
    using View = polyglue_bytes_view;
    static constexpr auto shape = Shape::borrowed;

    static std::span<const std::uint8_t> read(polyglue_bytes_view value, Limits&) {
        Check::require(value.size == 0 || value.data != nullptr);
        return {value.data, static_cast<std::size_t>(value.size)};
    }

    static polyglue_bytes_view view(std::span<const std::uint8_t> value, Memory&) noexcept { return {value.data(), value.size()}; }
};

template <>
struct Convert<std::span<std::uint8_t>> {
    using View = polyglue_mutable_bytes_view;
    static constexpr auto shape = Shape::borrowed;

    static std::span<std::uint8_t> read(polyglue_mutable_bytes_view value, Limits&) {
        Check::require(value.size == 0 || value.data != nullptr);
        return {value.data, static_cast<std::size_t>(value.size)};
    }

    static polyglue_mutable_bytes_view view(std::span<std::uint8_t> value, Memory&) noexcept { return {value.data(), value.size()}; }
};

// The types that cross as a ticket. A view lends one, and a result gives one that C releases.
template <typename T, typename Ticket>
struct ConvertTicket {
    using View = polyglue_token;
    static constexpr auto shape = Shape::ticket;

    static polyglue_token view(const T& value, Memory& memory) { return memory.keep(Convert<T>::bind(value)).token(); }
    static polyglue_token give(T value) { return Convert<T>::bind(value).release(); }
};

template <typename T>
    requires std::is_class_v<T>
struct Convert<std::shared_ptr<T>> : ConvertTicket<std::shared_ptr<T>, detail::Owner> {
    static std::shared_ptr<T> read(polyglue_token owner, Limits&) {
        Check::require(!polyglue_provider_is_empty(owner));
        return detail::Object<T>::open(owner);
    }

    static detail::Owner bind(const std::shared_ptr<T>& object) { return detail::Object<T>::bind(object); }
};

template <typename Function>
struct ConvertCallback : ConvertTicket<Function, detail::Owner> {
    static Function read(polyglue_token owner, Limits&) {
        Check::require(!polyglue_provider_is_empty(owner));
        return bridge::Callback<Function>::open(owner);
    }

    static detail::Owner bind(const Function& function) { return bridge::Callback<Function>::bind(function); }
};

template <typename Signature>
struct Convert<std::function<Signature>> : ConvertCallback<std::function<Signature>> {};

template <typename Signature>
struct Convert<AsyncCallback<Signature>> : ConvertCallback<AsyncCallback<Signature>> {};

template <typename T>
struct Convert<WeakRef<T>> : ConvertTicket<WeakRef<T>, detail::WeakOwner> {
    static WeakRef<T> read(polyglue_token weak, Limits&) {
        Check::require(!polyglue_provider_is_empty(weak));
        return detail::WeakRefAbi::retain<T>(weak);
    }

    static detail::WeakOwner bind(const WeakRef<T>& reference) { return detail::WeakRefAbi::bind(reference); }
};

template <>
struct Convert<DataRef> : ConvertTicket<DataRef, detail::DataOwner> {
    static DataRef read(polyglue_token owner, Limits&) {
        Check::require(!polyglue_provider_is_empty(owner));
        return detail::DataRefAbi::retain(owner);
    }

    static detail::DataOwner bind(const DataRef& data) {
        Check::require(static_cast<bool>(data));
        return detail::DataOwner::retain(detail::DataRefAbi::token(data));
    }
};

template <typename T>
struct Convert<std::optional<T>> {
    using View = const c::View<T>*;
    static constexpr auto shape = Shape::borrowed;

    static std::optional<T> read(View value, Limits& limits) { return value == nullptr ? std::nullopt : std::optional<T>(Convert<T>::read(*Check::items<c::View<T>>(value, 1, limits), limits)); }

    static View view(const std::optional<T>& value, Memory& memory) {
        if (!value) {
            return nullptr;
        }

        auto* output = memory.allocate<c::View<T>>(1);
        *output = Convert<T>::view(*value, memory);
        return output;
    }
};

// The items of a list, a set or a map.
class Items {
   public:
    template <typename T, typename Values>
    static const c::View<T>* view(const Values& values, Memory& memory) {
        auto* output = memory.allocate<c::View<T>>(values.size());
        std::ranges::transform(values, output, [&memory](const T& value) { return Convert<T>::view(value, memory); });
        return output;
    }
};

template <typename T>
struct Convert<std::vector<T>> {
    using View = polyglue_list;
    static constexpr auto shape = Shape::borrowed;

    static std::vector<T> read(polyglue_list value, Limits& limits) {
        const auto* items = Check::items<c::View<T>>(value.items, value.count, limits);
        std::vector<T> result;
        result.reserve(static_cast<std::size_t>(value.count));
        std::transform(items, items + value.count, std::back_inserter(result), [&limits](const c::View<T>& item) { return Convert<T>::read(item, limits); });
        return result;
    }

    static polyglue_list view(const std::vector<T>& value, Memory& memory) { return {Items::view<T>(value, memory), value.size()}; }
};

// A list of numbers is one block, which a view lends without a copy.
template <typename T>
    requires std::is_arithmetic_v<T>
struct Convert<std::vector<T>> {
    using View = polyglue_list;
    static constexpr auto shape = Shape::borrowed;

    static std::vector<T> read(polyglue_list value, Limits& limits) {
        limits.numbers(value.count, sizeof(T));
        const auto* items = Check::block<T>(value.items, value.count);
        return {items, items + value.count};
    }

    static polyglue_list view(const std::vector<T>& value, Memory& memory) {
        memory.limits.numbers(value.size(), sizeof(T));
        return {value.data(), value.size()};
    }
};

template <>
struct Convert<std::vector<bool>> {
    using View = polyglue_list;
    static constexpr auto shape = Shape::borrowed;

    static std::vector<bool> read(polyglue_list value, Limits& limits) {
        limits.numbers(value.count, sizeof(std::uint8_t));
        const auto* items = Check::block<std::uint8_t>(value.items, value.count);
        std::vector<bool> result(static_cast<std::size_t>(value.count));
        std::transform(items, items + value.count, result.begin(), [&limits](std::uint8_t item) { return Convert<bool>::read(item, limits); });
        return result;
    }

    static polyglue_list view(const std::vector<bool>& value, Memory& memory) {
        memory.limits.numbers(value.size(), sizeof(std::uint8_t));
        auto* output = memory.block<std::uint8_t>(value.size());
        std::ranges::transform(value, output, [](bool item) { return item ? std::uint8_t{1} : std::uint8_t{0}; });
        return {output, value.size()};
    }
};

template <typename T>
struct Convert<std::set<T>> {
    using View = polyglue_list;
    static constexpr auto shape = Shape::borrowed;

    static std::set<T> read(polyglue_list value, Limits& limits) {
        const auto* items = Check::items<c::View<T>>(value.items, value.count, limits);
        std::set<T> result;

        for (std::uint64_t index = 0; index < value.count; ++index) {
            Check::require(result.insert(Convert<T>::read(items[index], limits)).second);
        }

        return result;
    }

    static polyglue_list view(const std::set<T>& value, Memory& memory) { return {Items::view<T>(value, memory), value.size()}; }
};

template <typename Key, typename T>
struct Convert<std::map<Key, T>> {
    using View = polyglue_map;
    static constexpr auto shape = Shape::borrowed;

    static std::map<Key, T> read(polyglue_map value, Limits& limits) {
        const auto* keys = Check::items<c::View<Key>>(value.keys, value.count, limits);
        const auto* values = Check::items<c::View<T>>(value.values, value.count, limits);
        std::map<Key, T> result;

        for (std::uint64_t index = 0; index < value.count; ++index) {
            Check::require(result.emplace(Convert<Key>::read(keys[index], limits), Convert<T>::read(values[index], limits)).second);
        }

        return result;
    }

    static polyglue_map view(const std::map<Key, T>& value, Memory& memory) {
        auto* keys = memory.allocate<c::View<Key>>(value.size());
        auto* values = memory.allocate<c::View<T>>(value.size());
        std::size_t index = 0;

        for (const auto& [key, item] : value) {
            keys[index] = Convert<Key>::view(key, memory);
            values[index++] = Convert<T>::view(item, memory);
        }

        return {keys, values, value.size()};
    }
};

template <typename T, typename E>
struct Convert<Result<T, E>> {
    using View = polyglue_result;
    static constexpr auto shape = Shape::borrowed;

    static Result<T, E> read(polyglue_result value, Limits& limits) {
        Check::require(value.failed <= 1);

        if (value.failed == 1) {
            return Result<T, E>::failure(Convert<E>::read(*one<E>(value, limits), limits));
        }

        if constexpr (std::is_void_v<T>) {
            return Result<T, E>::success();
        } else {
            return Result<T, E>::success(Convert<T>::read(*one<T>(value, limits), limits));
        }
    }

    static polyglue_result view(const Result<T, E>& value, Memory& memory) {
        if (!value.isSuccess()) {
            return {1, one<E>(value.error(), memory)};
        }

        if constexpr (std::is_void_v<T>) {
            return {0, nullptr};
        } else {
            return {0, one<T>(value.value(), memory)};
        }
    }

   private:
    template <typename Branch>
    static const c::View<Branch>* one(polyglue_result value, Limits& limits) {
        return Check::items<c::View<Branch>>(value.value, 1, limits);
    }

    template <typename Branch>
    static const c::View<Branch>* one(const Branch& value, Memory& memory) {
        auto* output = memory.allocate<c::View<Branch>>(1);
        *output = Convert<Branch>::view(value, memory);
        return output;
    }
};

// The members of a record in C, in the order of the IDL. Generated code specializes Convert with this base.
template <typename T, typename Struct, auto... Members>
struct ConvertRecord {
    using View = Struct;
    static constexpr auto shape = std::apply([](auto... fields) { return ((Convert<std::remove_cvref_t<decltype(std::declval<T&>().*fields)>>::shape == Shape::plain) && ...) ? Shape::plain : Shape::borrowed; }, bridge::Record<T>::fields);

    static T read(const Struct& value, Limits& limits) {
        const Limits::Nesting nesting(limits);
        return read(value, limits, std::index_sequence_for<decltype(Members)...>());
    }

    static Struct view(const T& value, Memory& memory) {
        const Limits::Nesting nesting(memory.limits);
        return std::apply([&](auto... fields) { return Struct{Convert<std::remove_cvref_t<decltype(value.*fields)>>::view(value.*fields, memory)...}; }, bridge::Record<T>::fields);
    }

   private:
    static constexpr auto members = std::tuple(Members...);

    template <std::size_t Index>
    using Field = std::remove_cvref_t<decltype(std::declval<T&>().*std::get<Index>(bridge::Record<T>::fields))>;

    // Braces read the members in order.
    template <std::size_t... Index>
    static T read(const Struct& value, Limits& limits, std::index_sequence<Index...>) {
        return T{Convert<Field<Index>>::read(value.*std::get<Index>(members), limits)...};
    }
};

// A variant, whose cases are the alternatives of its value. Generated code specializes Convert with this base.
template <typename T, typename Struct>
struct ConvertVariant {
    using View = Struct;
    static constexpr auto shape = Shape::borrowed;

    static T read(const Struct& value, Limits& limits) { return read(value, limits, std::make_index_sequence<std::variant_size_v<Cases>>()); }

    static Struct view(const T& value, Memory& memory) {
        const Limits::Nesting nesting(memory.limits);
        // clang-format off
        return std::visit([&](const auto& item) -> Struct {
            if constexpr (requires { item.value; }) {
                using Payload = std::remove_cvref_t<decltype(item.value)>;
                auto* output = memory.allocate<c::View<Payload>>(1);
                *output = Convert<Payload>::view(item.value, memory);
                return {static_cast<std::uint32_t>(value.value.index()), output};
            } else {
                return {static_cast<std::uint32_t>(value.value.index()), nullptr};
            }
        }, value.value);
        // clang-format on
    }

   private:
    using Cases = decltype(T::value);

    template <std::size_t... Index>
    static T read(const Struct& value, Limits& limits, std::index_sequence<Index...>) {
        const Limits::Nesting nesting(limits);
        std::optional<T> result;
        (void)((value.tag == Index && (result.emplace(T{readCase<std::variant_alternative_t<Index, Cases>>(value, limits)}), true)) || ...);
        Check::require(result.has_value());
        return std::move(*result);
    }

    template <typename Case>
    static Case readCase(const Struct& value, Limits& limits) {
        if constexpr (requires(Case item) { item.value; }) {
            using Payload = decltype(Case::value);
            return Case{Convert<Payload>::read(*Check::items<c::View<Payload>>(value.value, 1, limits), limits)};
        } else {
            return Case{};
        }
    }
};

// An external type crosses as the representation its adapter makes.
template <typename T>
    requires requires { typename bridge::External<T>::Value; }
struct Convert<T> {
    using Value = typename bridge::External<T>::Value;
    using View = c::View<Value>;
    static constexpr auto shape = Convert<Value>::shape;

    static T read(const View& value, Limits& limits) { return bridge::External<T>::read(Convert<Value>::read(value, limits)); }
    static View view(const T& value, Memory& memory) { return Convert<Value>::view(memory.keep(bridge::External<T>::write(value)), memory); }
    static View give(T value)
        requires(Convert<Value>::shape == Shape::ticket)
    {
        return Convert<Value>::give(bridge::External<T>::write(value));
    }
};

}  // namespace polyglue::c

#endif
