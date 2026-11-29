#ifndef POLYGLUE_SCALAR_ARRAY_HPP
#define POLYGLUE_SCALAR_ARRAY_HPP

#include <polyglue/array.h>

#include <cstdint>
#include <new>
#include <polyglue/bool-array.hpp>
#include <polyglue/runtime-error.hpp>
#include <type_traits>
#include <vector>

namespace polyglue {

class ScalarArray {
   public:
    template <typename Element, bool List = false>
    using Value = std::conditional_t<std::is_same_v<Element, bool> && !List, BoolArray, std::vector<Element>>;

    template <typename Element>
    static pg_array_view view(const std::vector<Element>& input) noexcept {
        return {input.data(), input.size()};
    }

    static pg_array_view view(const BoolArray& input) noexcept { return view(input.bytes_); }

    template <typename Element, bool List = false>
    static Value<Element, List> copy(pg_array_view source) {
        const auto status = pg_array_validate(sequence_kind<Element, List>(), source);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }

        return materialize<Element, List>(source);
    }

    template <typename Element, bool List = false>
    static Value<Element, List> copy(pg_token owner) {
        Value<Element, List> result;
        const auto reader = [](void* cookie, pg_array_view source) noexcept -> pg_status {
            try {
                *static_cast<Value<Element, List>*>(cookie) = materialize<Element, List>(source);
                return PG_OK;
            } catch (const std::bad_alloc&) {
                return PG_RESOURCE_EXHAUSTED;
            } catch (...) {
                return PG_INVALID_DESCRIPTOR;
            }
        };
        const auto status = pg_array_read(owner, sequence_kind<Element, List>(), reader, &result);

        if (status != PG_OK) {
            throw RuntimeError(status);
        }

        return result;
    }

   private:
    template <typename Element, bool List>
    static consteval pg_scalar_kind sequence_kind() {
        return kind<Element>() + (List ? PG_LIST_BOOL - PG_SCALAR_BOOL : 0);
    }

    template <typename Element>
    static consteval pg_scalar_kind kind() {
        if constexpr (std::is_same_v<Element, bool>) {
            return PG_SCALAR_BOOL;
        } else if constexpr (std::is_same_v<Element, std::int8_t>) {
            return PG_SCALAR_I8;
        } else if constexpr (std::is_same_v<Element, std::uint8_t>) {
            return PG_SCALAR_U8;
        } else if constexpr (std::is_same_v<Element, std::int16_t>) {
            return PG_SCALAR_I16;
        } else if constexpr (std::is_same_v<Element, std::uint16_t>) {
            return PG_SCALAR_U16;
        } else if constexpr (std::is_same_v<Element, std::int32_t>) {
            return PG_SCALAR_I32;
        } else if constexpr (std::is_same_v<Element, std::uint32_t>) {
            return PG_SCALAR_U32;
        } else if constexpr (std::is_same_v<Element, std::int64_t>) {
            return PG_SCALAR_I64;
        } else if constexpr (std::is_same_v<Element, std::uint64_t>) {
            return PG_SCALAR_U64;
        } else if constexpr (std::is_same_v<Element, float>) {
            return PG_SCALAR_F32;
        } else {
            static_assert(std::is_same_v<Element, double>);
            return PG_SCALAR_F64;
        }
    }

    template <typename Element, bool List>
    static Value<Element, List> materialize(pg_array_view source) {
        if (source.count == 0) {
            return {};
        }

        if constexpr (std::is_same_v<Element, bool>) {
            const auto* data = static_cast<const std::uint8_t*>(source.data);
            if constexpr (List) {
                return std::vector<bool>(data, data + source.count);
            } else {
                BoolArray value;
                value.bytes_.assign(data, data + source.count);
                return value;
            }
        } else {
            const auto* data = static_cast<const Element*>(source.data);
            return {data, data + source.count};
        }
    }
};

}  // namespace polyglue

#endif
