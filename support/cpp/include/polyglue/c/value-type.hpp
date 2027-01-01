#ifndef POLYGLUE_C_VALUE_TYPE_HPP
#define POLYGLUE_C_VALUE_TYPE_HPP

#include <polyglue/bridge.h>

#include <cstdint>
#include <memory>
#include <polyglue/c/convert.hpp>
#include <polyglue/c/memory.hpp>
#include <polyglue/c/shape.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/limits.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/type-contract.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::c {

template <>
struct Convert<void> {
    static constexpr auto shape = Shape::plain;
};

// Describes a type to the runtime, whose generic functions then read and write its values for C.
template <typename T>
class ValueType {
   public:
    // Names how the value crosses to the code that takes it, before the token of its operation or stream leaves C++.
    static void bindReader(abi::Token token) { bind(token, abi::valueReader); }

    // Names how the value crosses from the code that gives it.
    static void bindWriter(abi::Token token) { bind(token, abi::valueWriter); }

    static abi::Status POLYGLUE_CALL read(const void* view, abi::Payload* output, abi::ErrorDetails** details) noexcept {
        try {
            if constexpr (!std::is_void_v<T>) {
                detail::Limits limits;
                auto owned = std::make_unique<T>(Convert<T>::read(*static_cast<const View<T>*>(view), limits));
                *output = {owned.release(), ValueType::destroy<T>, sizeof(T) + limits.total()};
            }

            return Status::Ok;
        } catch (...) {
            return detail::Failure::refuse(details);
        }
    }

    static abi::Status POLYGLUE_CALL write(void* input, void* view, abi::Payload* memory, abi::ErrorDetails** details) noexcept {
        try {
            if constexpr (!std::is_void_v<T>) {
                auto& source = *static_cast<T*>(input);
                auto& output = *static_cast<View<T>*>(view);

                if constexpr (Convert<T>::shape == Shape::ticket) {
                    output = Convert<T>::give(std::move(source));
                } else if constexpr (Convert<T>::shape == Shape::plain) {
                    Memory unused;
                    output = Convert<T>::view(source, unused);
                } else {
                    auto held = std::make_unique<Held>(std::move(source));
                    output = Convert<T>::view(held->value, held->memory);
                    const auto size = sizeof(Held) + held->memory.limits.total();
                    *memory = {held.release(), ValueType::destroy<Held>, size};
                }
            }

            return Status::Ok;
        } catch (...) {
            return detail::Failure::refuse(details);
        }
    }

    // Writes the result of a call, and gives the memory it borrows from to its owner.
    template <typename Value>
    static void answer(Value value, View<Value>* result, abi::Token* owner) {
        abi::Payload memory{};
        abi::ErrorDetails* details = nullptr;
        const auto status = write(&value, result, &memory, &details);

        if (status != Status::Ok) {
            throw detail::Failure::adopt(status, details);
        }

        if constexpr (Convert<Value>::shape == Shape::borrowed) {
            detail::RuntimeCall runtime;
            const auto adopted = polyglue_value_adopt(detail::Runtime::context(), &memory, owner, runtime.details());

            if (adopted != Status::Ok) {
                memory.destroy(memory.data);
                runtime.require(adopted);
            }
        }
    }

   private:
    static void bind(abi::Token token, std::uint32_t side) {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_value_bind(token, side, &value, runtime.details()));
    }

    // A value with everything its C value borrows from.
    struct Held {
        explicit Held(T source) : value(std::move(source)) {}

        T value;
        Memory memory;
    };

    template <typename Value>
    static void POLYGLUE_CALL destroy(void* data) noexcept {
        const std::unique_ptr<Value> owned(static_cast<Value*>(data));
    }

    static constexpr std::uint32_t size() {
        if constexpr (std::is_void_v<T>) {
            return 0;
        } else {
            return sizeof(View<T>);
        }
    }

   public:
    static constexpr abi::ValueType value{detail::TypeContract<T>::value, size(), Convert<T>::shape == Shape::borrowed ? 1u : 0u, ValueType::read, ValueType::write};
};

template <typename T>
struct Convert<StreamSource<T>> {
    using View = polyglue_token;
    static constexpr auto shape = Shape::ticket;

    // A stream has one source, which moves to its reader.
    static StreamSource<T> read(polyglue_token source, Limits&) {
        ValueType<T>::bindWriter(source);
        return detail::StreamAbi::adopt<T>(source);
    }

    static polyglue_token give(StreamSource<T> source) {
        const auto token = detail::StreamAbi::release(source);
        detail::StreamOwner owner(token);
        ValueType<T>::bindReader(token);
        return owner.release();
    }
};

}  // namespace polyglue::c

#endif
