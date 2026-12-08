#ifndef POLYGLUE_VALUE_HPP
#define POLYGLUE_VALUE_HPP

#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <new>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <vector>

namespace polyglue::detail {

class Value {
   public:
    static abi::BytesView view(const std::string& text) noexcept {
        return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static abi::BytesView view(const std::vector<std::uint8_t>& bytes) noexcept {
        return {bytes.data(), bytes.size()};
    }

    static std::string text(abi::BytesView source) {
        return source.size ? std::string(reinterpret_cast<const char*>(source.data), static_cast<std::size_t>(source.size)) : std::string{};
    }

    static std::vector<std::uint8_t> bytes(abi::BytesView source) {
        return source.size ? std::vector<std::uint8_t>(source.data, source.data + source.size) : std::vector<std::uint8_t>{};
    }

    static std::string text(abi::Token owner) {
        return read<abi::valueUtf8, std::string>(owner, [](abi::BytesView source) { return text(source); });
    }

    static std::vector<std::uint8_t> bytes(abi::Token owner) {
        return read<abi::valueBytes, std::vector<std::uint8_t>>(owner, [](abi::BytesView source) { return bytes(source); });
    }

   private:
    template <abi::ValueKind Kind, typename Type, typename Copy>
    static Type read(abi::Token owner, Copy) {
        Type result;
        const auto reader = [](void* cookie, abi::BytesView source) noexcept -> abi::Status {
            try {
                *static_cast<Type*>(cookie) = Copy{}(source);
                return Status::Ok;
            } catch (const std::bad_alloc&) {
                return Status::ResourceExhausted;
            } catch (...) {
                return Status::InvalidDescriptor;
            }
        };
        const auto status = static_cast<Status>(polyglue_value_read(owner, Kind, reader, &result));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return result;
    }
};

}  // namespace polyglue::detail

#endif
