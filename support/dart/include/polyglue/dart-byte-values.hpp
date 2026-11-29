#ifndef POLYGLUE_DART_BYTE_VALUES_HPP
#define POLYGLUE_DART_BYTE_VALUES_HPP

#include <polyglue/value-capture.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <vector>

namespace polyglue::dart {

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

        try {
            storage.resize(static_cast<std::size_t>(size));
        } catch (const std::bad_alloc&) {
            return PG_RESOURCE_EXHAUSTED;
        }

        output = {storage.data(), size};
        publish(index, output);
        return PG_OK;
    }

    pg_status copy(std::uint32_t index, pg_value_kind kind, pg_token owner) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto reader = [](void* cookie, pg_bytes_view value) noexcept -> pg_status {
            const auto& target = *static_cast<const Target*>(cookie);
            pg_bytes_view output{};
            const auto status = target.values.allocate(target.index, value.size, output);

            if (status == PG_OK && value.size != 0) {
                std::memcpy(target.values.slots_[target.index].storage.data(), value.data, static_cast<std::size_t>(value.size));
            }

            return status;
        };

        return pg_value_read(owner, kind, reader, &target);
    }

   private:
    struct Slot {
        std::vector<std::uint8_t> storage;
        pg_bytes_view view{};
        bool present = false;
    };

    explicit ByteValues(std::uint32_t count) : slots_(count) {}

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

}  // namespace polyglue::dart

#endif
