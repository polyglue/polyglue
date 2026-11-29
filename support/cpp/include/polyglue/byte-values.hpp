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
        return index < slots_.size() && slots_[index].present;
    }

    static bool matches(const ByteValues* values, std::uint32_t count) noexcept {
        return count == 0 ? values == nullptr : values != nullptr && values->slots_.size() == count;
    }

    pg_bytes_view view(std::size_t index) const noexcept {
        return slots_[index].view;
    }

    std::uint64_t size() const noexcept {
        return size_;
    }

    pg_status borrow(std::uint32_t index, pg_bytes_view value) noexcept {
        const auto status = reserve(index, value.size);

        if (status != PG_OK) {
            return status;
        }

        publish(index, value);
        return PG_OK;
    }

    pg_status allocate(std::uint32_t index, std::uint64_t size, pg_bytes_view& output) noexcept {
        const auto status = reserve(index, size);

        if (status != PG_OK) {
            return status;
        }

        auto& storage = slots_[index].storage;

        if (size != 0) {
            storage.reset(std::calloc(static_cast<std::size_t>(size), 1));

            if (!storage) {
                return PG_RESOURCE_EXHAUSTED;
            }
        }

        output = {static_cast<const std::uint8_t*>(storage.get()), size};
        publish(index, output);
        return PG_OK;
    }

    pg_status copy(std::uint32_t index, pg_value_kind kind, pg_token owner) noexcept {
        return copy_value(index, kind, owner, pg_value_read);
    }

    pg_status pack_list(std::uint32_t index, pg_list_kind kind, pg_list_view value) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto allocator = [](void* cookie, std::uint64_t size, std::uint8_t** output) noexcept -> pg_status {
            const auto& target = *static_cast<const Target*>(cookie);
            pg_bytes_view bytes{};
            const auto status = target.values.allocate(target.index, size, bytes);
            *output = const_cast<std::uint8_t*>(bytes.data);
            return status;
        };

        return pg_list_pack(kind, value, allocator, &target);
    }

    pg_status copy_list(std::uint32_t index, pg_list_kind kind, pg_token owner) noexcept {
        return copy_value(index, kind, owner, pg_list_read_packed);
    }

    template <typename Element>
    pg_status array(std::uint32_t index, pg_scalar_kind kind, pg_array_view& output) const noexcept {
        if (!has(index)) {
            return PG_INVALID_ARGUMENT;
        }

        const auto bytes = view(index);

        if (bytes.size % sizeof(Element) != 0) {
            return PG_INVALID_ARGUMENT;
        }

        output = {bytes.data, bytes.size / sizeof(Element)};
        return pg_array_validate(kind, output);
    }

    template <typename Element>
    pg_status borrow_array(std::uint32_t index, pg_scalar_kind kind, pg_array_view value) noexcept {
        const auto status = pg_array_validate(kind, value);
        return status == PG_OK ? borrow(index, array_bytes<Element>(value)) : status;
    }

    template <typename Element>
    pg_status copy_array(std::uint32_t index, pg_scalar_kind kind, pg_token owner) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto reader = [](void* cookie, pg_array_view value) noexcept -> pg_status {
            const auto& target = *static_cast<const Target*>(cookie);
            return target.values.copy_bytes(target.index, array_bytes<Element>(value));
        };

        return pg_array_read(owner, kind, reader, &target);
    }

   private:
    struct Slot {
        std::unique_ptr<void, decltype(&std::free)> storage{nullptr, std::free};
        pg_bytes_view view{};
        bool present = false;
    };

    explicit ByteValues(std::uint32_t count) : slots_(count) {}

    template <typename Element>
    static pg_bytes_view array_bytes(pg_array_view value) noexcept {
        return {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)};
    }

    pg_status copy_value(std::uint32_t index, pg_value_kind kind, pg_token owner, decltype(&pg_value_read) read) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto reader = [](void* cookie, pg_bytes_view value) noexcept -> pg_status {
            const auto& target = *static_cast<const Target*>(cookie);
            return target.values.copy_bytes(target.index, value);
        };

        return read(owner, kind, reader, &target);
    }

    pg_status copy_bytes(std::uint32_t index, pg_bytes_view value) noexcept {
        pg_bytes_view output{};
        const auto status = allocate(index, value.size, output);

        if (status == PG_OK && value.size != 0) {
            std::memcpy(slots_[index].storage.get(), value.data, static_cast<std::size_t>(value.size));
        }

        return status;
    }

    pg_status reserve(std::uint32_t index, std::uint64_t size) const noexcept {
        if (index >= slots_.size() || slots_[index].present) {
            return PG_INVALID_DESCRIPTOR;
        }

        if (size > PG_DEFAULT_MAX_VALUE_BYTES || size > PG_DEFAULT_MAX_CONVERSION_BYTES - size_) {
            return PG_RESOURCE_EXHAUSTED;
        }

        return PG_OK;
    }

    void publish(std::uint32_t index, pg_bytes_view view) noexcept {
        slots_[index].view = view;
        slots_[index].present = true;
        size_ += view.size;
    }

    std::vector<Slot> slots_;
    std::uint64_t size_ = 0;
};

}  // namespace polyglue

#endif
