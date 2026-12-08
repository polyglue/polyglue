#ifndef POLYGLUE_SCALAR_ARRAY_HPP
#define POLYGLUE_SCALAR_ARRAY_HPP

#include <polyglue/array.h>

#include <cstdint>
#include <new>
#include <polyglue/bool-array.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <type_traits>
#include <vector>

namespace polyglue::detail {

class ScalarArray {
   public:
    template <typename Element, bool List = false>
    using Value = std::conditional_t<std::is_same_v<Element, bool> && !List, BoolArray, std::vector<Element>>;

    template <typename Element>
    static abi::ArrayView view(const std::vector<Element>& input) noexcept {
        return {input.data(), input.size()};
    }

    static abi::ArrayView view(const BoolArray& input) noexcept { return view(input.storedBytes); }

    template <typename Element, bool List = false>
    static Value<Element, List> copy(abi::ArrayView source) {
        const auto status = static_cast<Status>(polyglue_array_validate(sequenceKind<Element, List>(), source));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return materialize<Element, List>(source);
    }

    template <typename Element, bool List = false>
    static Value<Element, List> copy(abi::Token owner) {
        Value<Element, List> result;
        const auto reader = [](void* cookie, abi::ArrayView source) noexcept -> abi::Status {
            try {
                *static_cast<Value<Element, List>*>(cookie) = materialize<Element, List>(source);
                return Status::Ok;
            } catch (const std::bad_alloc&) {
                return Status::ResourceExhausted;
            } catch (...) {
                return Status::InvalidDescriptor;
            }
        };
        const auto status = static_cast<Status>(polyglue_array_read(owner, sequenceKind<Element, List>(), reader, &result));

        if (status != Status::Ok) {
            throw RuntimeError(status);
        }

        return result;
    }

   private:
    template <typename Element, bool List>
    static consteval abi::ScalarKind sequenceKind() {
        return kind<Element>() + (List ? abi::listBool - abi::scalarBool : 0);
    }

    template <typename Element>
    static consteval abi::ScalarKind kind() {
        if constexpr (std::is_same_v<Element, bool>) {
            return abi::scalarBool;
        } else if constexpr (std::is_same_v<Element, std::int8_t>) {
            return abi::scalarI8;
        } else if constexpr (std::is_same_v<Element, std::uint8_t>) {
            return abi::scalarU8;
        } else if constexpr (std::is_same_v<Element, std::int16_t>) {
            return abi::scalarI16;
        } else if constexpr (std::is_same_v<Element, std::uint16_t>) {
            return abi::scalarU16;
        } else if constexpr (std::is_same_v<Element, std::int32_t>) {
            return abi::scalarI32;
        } else if constexpr (std::is_same_v<Element, std::uint32_t>) {
            return abi::scalarU32;
        } else if constexpr (std::is_same_v<Element, std::int64_t>) {
            return abi::scalarI64;
        } else if constexpr (std::is_same_v<Element, std::uint64_t>) {
            return abi::scalarU64;
        } else if constexpr (std::is_same_v<Element, float>) {
            return abi::scalarF32;
        } else {
            static_assert(std::is_same_v<Element, double>);
            return abi::scalarF64;
        }
    }

    template <typename Element, bool List>
    static Value<Element, List> materialize(abi::ArrayView source) {
        if (source.count == 0) {
            return {};
        }

        if constexpr (std::is_same_v<Element, bool>) {
            const auto* data = static_cast<const std::uint8_t*>(source.data);
            if constexpr (List) {
                return std::vector<bool>(data, data + source.count);
            } else {
                BoolArray value;
                value.storedBytes.assign(data, data + source.count);
                return value;
            }
        } else {
            const auto* data = static_cast<const Element*>(source.data);
            return {data, data + source.count};
        }
    }
};

}  // namespace polyglue::detail

#endif
