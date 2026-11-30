#ifndef POLYGLUE_BYTE_VALUES_HPP
#define POLYGLUE_BYTE_VALUES_HPP

#include <polyglue/array.h>
#include <polyglue/list-capture.h>
#include <polyglue/value-capture.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <vector>

namespace polyglue {

class ByteValues {
   public:
    static std::unique_ptr<ByteValues> create(std::uint32_t count) noexcept {
        if (count == 0 || count > 256) {
            return nullptr;
        }

        try {
            return std::unique_ptr<ByteValues>(new ByteValues(count));
        } catch (const std::bad_alloc&) {
            return nullptr;
        }
    }

    bool has(std::size_t index) const noexcept {
        return index < slots.size() && slots[index].present;
    }

    static bool matches(const ByteValues* values, std::uint32_t count) noexcept {
        return count == 0 ? values == nullptr : values != nullptr && values->slots.size() == count;
    }

    polyglue_bytes_view view(std::size_t index) const noexcept {
        return slots[index].view;
    }

    std::uint64_t size() const noexcept {
        return stored_size;
    }

    polyglue_status borrow(std::uint32_t index, polyglue_bytes_view value) noexcept {
        const auto status = reserve(index, value.size);

        if (status != POLYGLUE_OK) {
            return status;
        }

        publish(index, value);
        return POLYGLUE_OK;
    }

    polyglue_status allocate(std::uint32_t index, std::uint64_t size, polyglue_bytes_view& output) noexcept {
        const auto status = reserve(index, size);

        if (status != POLYGLUE_OK) {
            return status;
        }

        auto& storage = slots[index].storage;

        if (size != 0) {
            storage.reset(std::calloc(static_cast<std::size_t>(size), 1));

            if (!storage) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }
        }

        output = {static_cast<const std::uint8_t*>(storage.get()), size};
        publish(index, output);
        return POLYGLUE_OK;
    }

    polyglue_status copy(std::uint32_t index, polyglue_value_kind kind, polyglue_token owner) noexcept {
        return copy_value(index, kind, owner, polyglue_value_read);
    }

    polyglue_status pack_list(std::uint32_t index, polyglue_list_kind kind, polyglue_list_view value) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto allocator = [](void* cookie, std::uint64_t size, std::uint8_t** output) noexcept -> polyglue_status {
            const auto& target = *static_cast<const Target*>(cookie);
            polyglue_bytes_view bytes{};
            const auto status = target.values.allocate(target.index, size, bytes);
            *output = const_cast<std::uint8_t*>(bytes.data);
            return status;
        };

        return polyglue_list_pack(kind, value, allocator, &target);
    }

    polyglue_status copy_list(std::uint32_t index, polyglue_list_kind kind, polyglue_token owner) noexcept {
        return copy_value(index, kind, owner, polyglue_list_read_packed);
    }

    template <typename Element>
    polyglue_status array(std::uint32_t index, polyglue_scalar_kind kind, polyglue_array_view& output) const noexcept {
        if (!has(index)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        const auto bytes = view(index);

        if (bytes.size % sizeof(Element) != 0) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        output = {bytes.data, bytes.size / sizeof(Element)};
        return polyglue_array_validate(kind, output);
    }

    template <typename Element>
    polyglue_status borrow_array(std::uint32_t index, polyglue_scalar_kind kind, polyglue_array_view value) noexcept {
        const auto status = polyglue_array_validate(kind, value);
        return status == POLYGLUE_OK ? borrow(index, array_bytes<Element>(value)) : status;
    }

    template <typename Element>
    polyglue_status copy_array(std::uint32_t index, polyglue_scalar_kind kind, polyglue_token owner) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto reader = [](void* cookie, polyglue_array_view value) noexcept -> polyglue_status {
            const auto& target = *static_cast<const Target*>(cookie);
            return target.values.copy_bytes(target.index, array_bytes<Element>(value));
        };

        return polyglue_array_read(owner, kind, reader, &target);
    }

   private:
    struct Slot {
        std::unique_ptr<void, decltype(&std::free)> storage{nullptr, std::free};
        polyglue_bytes_view view{};
        bool present = false;
    };

    explicit ByteValues(std::uint32_t count) : slots(count) {}

    template <typename Element>
    static polyglue_bytes_view array_bytes(polyglue_array_view value) noexcept {
        return {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)};
    }

    polyglue_status copy_value(std::uint32_t index, polyglue_value_kind kind, polyglue_token owner, decltype(&polyglue_value_read) read) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto reader = [](void* cookie, polyglue_bytes_view value) noexcept -> polyglue_status {
            const auto& target = *static_cast<const Target*>(cookie);
            return target.values.copy_bytes(target.index, value);
        };

        return read(owner, kind, reader, &target);
    }

    polyglue_status copy_bytes(std::uint32_t index, polyglue_bytes_view value) noexcept {
        polyglue_bytes_view output{};
        const auto status = allocate(index, value.size, output);

        if (status == POLYGLUE_OK && value.size != 0) {
            std::memcpy(slots[index].storage.get(), value.data, static_cast<std::size_t>(value.size));
        }

        return status;
    }

    polyglue_status reserve(std::uint32_t index, std::uint64_t size) const noexcept {
        if (index >= slots.size() || slots[index].present) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        if (size > POLYGLUE_DEFAULT_MAX_VALUE_BYTES || size > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES - stored_size) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        return POLYGLUE_OK;
    }

    void publish(std::uint32_t index, polyglue_bytes_view view) noexcept {
        slots[index].view = view;
        slots[index].present = true;
        stored_size += view.size;
    }

    std::vector<Slot> slots;
    std::uint64_t stored_size = 0;
};

}  // namespace polyglue

#endif
