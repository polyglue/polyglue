#ifndef POLYGLUE_VALUE_HPP
#define POLYGLUE_VALUE_HPP

#include <polyglue/runtime-error.hpp>
#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

namespace polyglue {

class Value {
   public:
    static pg_bytes_view view(const std::string& text) noexcept {
        return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static pg_bytes_view view(const std::vector<std::uint8_t>& bytes) noexcept {
        return {bytes.data(), bytes.size()};
    }

    static std::string text(pg_bytes_view source) {
        return source.size ? std::string(reinterpret_cast<const char*>(source.data), static_cast<std::size_t>(source.size)) : std::string{};
    }

    static std::vector<std::uint8_t> bytes(pg_bytes_view source) {
        return source.size ? std::vector<std::uint8_t>(source.data, source.data + source.size) : std::vector<std::uint8_t>{};
    }

    static std::string text(pg_token owner) {
        return read<PG_VALUE_UTF8, std::string>(owner, [](pg_bytes_view source) { return text(source); });
    }

    static std::vector<std::uint8_t> bytes(pg_token owner) {
        return read<PG_VALUE_BYTES, std::vector<std::uint8_t>>(owner, [](pg_bytes_view source) { return bytes(source); });
    }

   private:
    template <pg_value_kind Kind, typename Type, typename Copy>
    static Type read(pg_token owner, Copy) {
        Type result;
        const auto reader = [](void* cookie, pg_bytes_view source) noexcept -> pg_status {
            try {
                *static_cast<Type*>(cookie) = Copy{}(source);
                return PG_OK;
            } catch (const std::bad_alloc&) {
                return PG_RESOURCE_EXHAUSTED;
            } catch (...) {
                return PG_INVALID_DESCRIPTOR;
            }
        };
        const auto status = pg_value_read(owner, Kind, reader, &result);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }

        return result;
    }
};

}  // namespace polyglue

#endif
