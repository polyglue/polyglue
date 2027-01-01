#ifndef POLYGLUE_WIRE_VALUE_TYPE_HPP
#define POLYGLUE_WIRE_VALUE_TYPE_HPP

#include <polyglue/bridge.h>

#include <cstdint>
#include <memory>
#include <polyglue/failure.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/type-contract.hpp>
#include <polyglue/wire/convert.hpp>
#include <polyglue/wire/reader.hpp>
#include <polyglue/wire/writer.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::wire {

// Describes a type to the runtime, whose generic functions then read and write its values as blocks of bytes.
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
                Reader reader(*static_cast<const abi::BytesView*>(view));
                auto owned = std::make_unique<T>(Convert<T>::read(reader));
                reader.finish();
                *output = {owned.release(), ValueType::destroy<T>, sizeof(T) + reader.limits.total()};
            }

            return Status::Ok;
        } catch (...) {
            return detail::Failure::refuse(details);
        }
    }

    static abi::Status POLYGLUE_CALL write(void* input, void* view, abi::Payload* memory, abi::ErrorDetails** details) noexcept {
        try {
            if constexpr (!std::is_void_v<T>) {
                auto writer = std::make_unique<Writer>();

                if constexpr (requires { Convert<T>::give(std::declval<T>(), *writer); }) {
                    Convert<T>::give(std::move(*static_cast<T*>(input)), *writer);
                } else {
                    Convert<T>::write(*static_cast<const T*>(input), *writer);
                }

                *static_cast<abi::BytesView*>(view) = writer->view();
                const auto size = sizeof(Writer) + writer->view().size;
                *memory = {writer.release(), ValueType::destroy<Writer>, size};
            }

            return Status::Ok;
        } catch (...) {
            return detail::Failure::refuse(details);
        }
    }

   private:
    static void bind(abi::Token token, std::uint32_t side) {
        detail::RuntimeCall runtime;
        runtime.require(polyglue_value_bind(token, side, &value, runtime.details()));
    }

    template <typename Value>
    static void POLYGLUE_CALL destroy(void* data) noexcept {
        const std::unique_ptr<Value> owned(static_cast<Value*>(data));
    }

   public:
    static constexpr abi::ValueType value{detail::TypeContract<T>::value, std::is_void_v<T> ? 0u : sizeof(abi::BytesView), std::is_void_v<T> ? 0u : 1u, ValueType::read, ValueType::write};
};

// A stream has one source, which moves to its reader.
template <typename T>
struct Convert<StreamSource<T>> {
    static StreamSource<T> read(Reader& reader) {
        const auto source = reader.read<abi::Token>();
        ValueType<T>::bindWriter(source);
        return detail::StreamAbi::adopt<T>(source);
    }

    static void give(StreamSource<T> source, Writer& writer) {
        const auto token = detail::StreamAbi::release(source);
        detail::StreamOwner owner(token);
        ValueType<T>::bindReader(token);
        writer.write(token);
        (void)owner.release();
    }
};

}  // namespace polyglue::wire

#endif
