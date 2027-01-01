#ifndef POLYGLUE_WIRE_CONVERT_HPP
#define POLYGLUE_WIRE_CONVERT_HPP

#include <polyglue/abi.h>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/bridge/external.hpp>
#include <polyglue/bridge/record.hpp>
#include <polyglue/c/convert.hpp>
#include <polyglue/limits.hpp>
#include <polyglue/result.hpp>
#include <polyglue/stream-abi.hpp>
#include <polyglue/stream-source.hpp>
#include <polyglue/text.hpp>
#include <polyglue/wire/identity.hpp>
#include <polyglue/wire/reader.hpp>
#include <polyglue/wire/writer.hpp>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace polyglue::wire {

// How a C++ type crosses as bytes. A number, an enum, a date and a ticket are written as in C.
template <typename T>
struct Convert {
    static T read(Reader& reader) { return c::Convert<T>::read(reader.read<c::View<T>>(), reader.limits); }
    static void write(const T& value, Writer& writer) { writer.write(c::Convert<T>::view(value, writer.memory)); }
};

// An interface is written as its owner, and as the host and the object when a language of the wire implements it.
template <typename T>
struct Convert<std::shared_ptr<T>> {
    static std::shared_ptr<T> read(Reader& reader) { return c::Convert<std::shared_ptr<T>>::read(reader.read<abi::Token>(), reader.limits); }

    static void write(const std::shared_ptr<T>& value, Writer& writer) {
        const auto owner = c::Convert<std::shared_ptr<T>>::view(value, writer.memory);
        writer.write(owner);
        writer.write(Identity::of<T>(owner));
    }
};

// A borrowed view is the address of its bytes and their count, which the language reads or writes during the call.
template <typename Byte>
    requires std::same_as<std::remove_const_t<Byte>, std::uint8_t>
struct Convert<std::span<Byte>> {
    static std::span<Byte> read(Reader& reader) {
        const auto address = reader.read<std::uint64_t>();
        const auto size = reader.read<std::uint64_t>();
        Reader::require((size == 0 || address != 0) && address <= std::numeric_limits<std::uintptr_t>::max() && size <= std::numeric_limits<std::size_t>::max());
        return {reinterpret_cast<Byte*>(static_cast<std::uintptr_t>(address)), static_cast<std::size_t>(size)};
    }

    static void write(std::span<Byte> value, Writer& writer) {
        writer.write(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(value.data())));
        writer.write(static_cast<std::uint64_t>(value.size()));
    }
};

template <typename T>
concept Number = std::is_arithmetic_v<T> && !std::same_as<T, bool>;

template <>
struct Convert<std::string> {
    static std::string read(Reader& reader) {
        const auto size = reader.read<std::uint32_t>();
        reader.limits.bytes(size);
        const std::string_view text(reinterpret_cast<const char*>(reader.take(size)), size);
        detail::Text::require(text);
        return std::string(text);
    }

    static void write(const std::string& value, Writer& writer) {
        writer.memory.limits.bytes(value.size());
        detail::Text::require(value);
        writer.write(static_cast<std::uint32_t>(value.size()));
        writer.append(value.data(), value.size());
    }
};

template <typename T>
struct Convert<std::optional<T>> {
    static std::optional<T> read(Reader& reader) { return reader.flag() ? std::optional<T>(Convert<T>::read(reader)) : std::nullopt; }

    static void write(const std::optional<T>& value, Writer& writer) {
        writer.write<std::uint8_t>(value.has_value() ? 1 : 0);

        if (value) {
            Convert<T>::write(*value, writer);
        }
    }
};

template <typename T>
struct Convert<std::vector<T>> {
    static std::vector<T> read(Reader& reader) {
        const auto count = std::is_arithmetic_v<T> ? reader.numbers(sizeof(T)) : reader.count(sizeof(T));

        if constexpr (Number<T>) {
            std::vector<T> result(count);

            if (count > 0) {
                std::memcpy(result.data(), reader.take(std::uint64_t{count} * sizeof(T)), count * sizeof(T));
            }

            return result;
        } else {
            std::vector<T> result;
            result.reserve(count);

            for (std::uint32_t index = 0; index < count; ++index) {
                result.push_back(Convert<T>::read(reader));
            }

            return result;
        }
    }

    static void write(const std::vector<T>& value, Writer& writer) {
        if constexpr (std::is_arithmetic_v<T>) {
            writer.numbers(value.size(), sizeof(T));
        } else {
            writer.count(value.size(), sizeof(T));
        }

        if constexpr (Number<T>) {
            writer.append(value.data(), value.size() * sizeof(T));
        } else {
            for (const auto& item : value) {
                Convert<T>::write(item, writer);
            }
        }
    }
};

template <typename T>
struct Convert<std::set<T>> {
    static std::set<T> read(Reader& reader) {
        const auto count = reader.count(sizeof(T));
        std::set<T> result;

        for (std::uint32_t index = 0; index < count; ++index) {
            Reader::require(result.insert(Convert<T>::read(reader)).second);
        }

        return result;
    }

    static void write(const std::set<T>& value, Writer& writer) {
        writer.count(value.size(), sizeof(T));

        for (const T& item : value) {
            Convert<T>::write(item, writer);
        }
    }
};

template <typename Key, typename T>
struct Convert<std::map<Key, T>> {
    static std::map<Key, T> read(Reader& reader) {
        const auto count = reader.count(sizeof(Key) + sizeof(T));
        std::map<Key, T> result;

        for (std::uint32_t index = 0; index < count; ++index) {
            auto key = Convert<Key>::read(reader);
            Reader::require(result.emplace(std::move(key), Convert<T>::read(reader)).second);
        }

        return result;
    }

    static void write(const std::map<Key, T>& value, Writer& writer) {
        writer.count(value.size(), sizeof(Key) + sizeof(T));

        for (const auto& [key, item] : value) {
            Convert<Key>::write(key, writer);
            Convert<T>::write(item, writer);
        }
    }
};

template <typename T, typename E>
struct Convert<Result<T, E>> {
    static Result<T, E> read(Reader& reader) {
        if (reader.flag()) {
            return Result<T, E>::failure(Convert<E>::read(reader));
        }

        if constexpr (std::is_void_v<T>) {
            return Result<T, E>::success();
        } else {
            return Result<T, E>::success(Convert<T>::read(reader));
        }
    }

    static void write(const Result<T, E>& value, Writer& writer) {
        writer.write<std::uint8_t>(value.isSuccess() ? 0 : 1);

        if (!value.isSuccess()) {
            Convert<E>::write(value.error(), writer);
        } else if constexpr (!std::is_void_v<T>) {
            Convert<T>::write(value.value(), writer);
        }
    }
};

// A record is its members in the order of the IDL.
template <typename T>
    requires requires { bridge::Record<T>::fields; }
struct Convert<T> {
    static T read(Reader& reader) {
        const detail::Limits::Nesting nesting(reader.limits);
        // Braces read the members in order.
        return std::apply([&](auto... fields) { return T{Convert<std::remove_cvref_t<decltype(std::declval<T&>().*fields)>>::read(reader)...}; }, bridge::Record<T>::fields);
    }

    static void write(const T& value, Writer& writer) {
        const detail::Limits::Nesting nesting(writer.memory.limits);
        std::apply([&](auto... fields) { (Convert<std::remove_cvref_t<decltype(value.*fields)>>::write(value.*fields, writer), ...); }, bridge::Record<T>::fields);
    }
};

template <typename T>
struct IsVariant : std::false_type {};

template <typename... Cases>
struct IsVariant<std::variant<Cases...>> : std::true_type {};

// A variant is the position of its case and the value of that case.
template <typename T>
    requires IsVariant<decltype(T::value)>::value
struct Convert<T> {
    static T read(Reader& reader) {
        const detail::Limits::Nesting nesting(reader.limits);
        return read(reader, reader.read<std::uint32_t>(), std::make_index_sequence<std::variant_size_v<Cases>>());
    }

    static void write(const T& value, Writer& writer) {
        const detail::Limits::Nesting nesting(writer.memory.limits);
        writer.write(static_cast<std::uint32_t>(value.value.index()));
        // clang-format off
        std::visit([&](const auto& item) {
            if constexpr (requires { item.value; }) {
                Convert<std::remove_cvref_t<decltype(item.value)>>::write(item.value, writer);
            }
        }, value.value);
        // clang-format on
    }

   private:
    using Cases = decltype(T::value);

    template <std::size_t... Index>
    static T read(Reader& reader, std::uint32_t tag, std::index_sequence<Index...>) {
        std::optional<T> result;
        (void)((tag == Index && (result.emplace(T{readCase<std::variant_alternative_t<Index, Cases>>(reader)}), true)) || ...);
        Reader::require(result.has_value());
        return std::move(*result);
    }

    template <typename Case>
    static Case readCase(Reader& reader) {
        if constexpr (requires(Case item) { item.value; }) {
            return Case{Convert<decltype(Case::value)>::read(reader)};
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

    static T read(Reader& reader) { return bridge::External<T>::read(Convert<Value>::read(reader)); }
    static void write(const T& value, Writer& writer) { Convert<Value>::write(bridge::External<T>::write(value), writer); }
};

}  // namespace polyglue::wire

#endif
