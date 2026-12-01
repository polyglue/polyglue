#ifndef POLYGLUE_VALUE_HPP
#define POLYGLUE_VALUE_HPP

#include <polyglue/runtime-error.hpp>
#include <polyglue/value.h>
#include <polyglue/status-code.hpp>

#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

namespace polyglue::detail {

class Value {
   public:
    static polyglue_bytes_view view(const std::string& text) noexcept {
        return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static polyglue_bytes_view view(const std::vector<std::uint8_t>& bytes) noexcept {
        return {bytes.data(), bytes.size()};
    }

    static std::string text(polyglue_bytes_view source) {
        return source.size ? std::string(reinterpret_cast<const char*>(source.data), static_cast<std::size_t>(source.size)) : std::string{};
    }

    static std::vector<std::uint8_t> bytes(polyglue_bytes_view source) {
        return source.size ? std::vector<std::uint8_t>(source.data, source.data + source.size) : std::vector<std::uint8_t>{};
    }

    static std::string text(polyglue_token owner) {
        return read<POLYGLUE_VALUE_UTF8, std::string>(owner, [](polyglue_bytes_view source) { return text(source); });
    }

    static std::vector<std::uint8_t> bytes(polyglue_token owner) {
        return read<POLYGLUE_VALUE_BYTES, std::vector<std::uint8_t>>(owner, [](polyglue_bytes_view source) { return bytes(source); });
    }

   private:
    template <polyglue_value_kind Kind, typename Type, typename Copy>
    static Type read(polyglue_token owner, Copy) {
        Type result;
        const auto reader = [](void* cookie, polyglue_bytes_view source) noexcept -> polyglue_status {
            try {
                *static_cast<Type*>(cookie) = Copy{}(source);
                return StatusCode::code(Status::Ok);
            } catch (const std::bad_alloc&) {
                return StatusCode::code(Status::ResourceExhausted);
            } catch (...) {
                return StatusCode::code(Status::InvalidDescriptor);
            }
        };
        const auto status = StatusCode::from(polyglue_value_read(owner, Kind, reader, &result));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return result;
    }
};

}  // namespace polyglue::detail

#endif
