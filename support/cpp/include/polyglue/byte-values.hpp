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
#include <utility>
#include <vector>

namespace polyglue::detail {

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

    abi::BytesView view(std::size_t index) const noexcept {
        return slots[index].view;
    }

    std::uint64_t size() const noexcept {
        return storedSize;
    }

    Status borrow(std::uint32_t index, abi::BytesView value) noexcept {
        const auto status = reserve(index, value.size);

        if (status != Status::Ok) {
            return status;
        }

        publish(index, value);
        return Status::Ok;
    }

    // Copies every slot that borrows memory it does not own, so the values stay valid after the borrowed memory is released.
    Status ownBorrowed() noexcept {
        for (auto& slot : slots) {
            if (!slot.present || slot.storage || slot.view.size == 0) {
                continue;
            }

            std::unique_ptr<void, decltype(&std::free)> storage{std::malloc(static_cast<std::size_t>(slot.view.size)), std::free};

            if (!storage) {
                return Status::ResourceExhausted;
            }

            std::memcpy(storage.get(), slot.view.data, static_cast<std::size_t>(slot.view.size));
            slot.view.data = static_cast<const std::uint8_t*>(storage.get());
            slot.storage = std::move(storage);
        }

        return Status::Ok;
    }

    Status allocate(std::uint32_t index, std::uint64_t size, abi::BytesView& output) noexcept {
        const auto status = reserve(index, size);

        if (status != Status::Ok) {
            return status;
        }

        auto& storage = slots[index].storage;

        if (size != 0) {
            storage.reset(std::calloc(static_cast<std::size_t>(size), 1));

            if (!storage) {
                return Status::ResourceExhausted;
            }
        }

        output = {static_cast<const std::uint8_t*>(storage.get()), size};
        publish(index, output);
        return Status::Ok;
    }

    Status copy(std::uint32_t index, abi::ValueKind kind, abi::Token owner) noexcept {
        return copyValue(index, kind, owner, polyglue_value_read);
    }

    Status packList(std::uint32_t index, abi::ListKind kind, abi::ListView value) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto allocator = [](void* cookie, std::uint64_t size, std::uint8_t** output) noexcept -> abi::Status {
            const auto& target = *static_cast<const Target*>(cookie);
            abi::BytesView bytes{};
            const auto status = target.values.allocate(target.index, size, bytes);
            *output = const_cast<std::uint8_t*>(bytes.data);
            return status;
        };

        return static_cast<Status>(polyglue_list_pack(kind, value, allocator, &target, nullptr));
    }

    Status copyList(std::uint32_t index, abi::ListKind kind, abi::Token owner) noexcept {
        return copyValue(index, kind, owner, polyglue_list_read_packed);
    }

    template <typename Element>
    Status array(std::uint32_t index, abi::ScalarKind kind, abi::ArrayView& output) const noexcept {
        if (!has(index)) {
            return Status::InvalidArgument;
        }

        const auto bytes = view(index);

        if (bytes.size % sizeof(Element) != 0) {
            return Status::InvalidArgument;
        }

        output = {bytes.data, bytes.size / sizeof(Element)};
        return static_cast<Status>(polyglue_array_validate(kind, output, nullptr));
    }

    template <typename Element>
    Status borrowArray(std::uint32_t index, abi::ScalarKind kind, abi::ArrayView value) noexcept {
        const auto status = static_cast<Status>(polyglue_array_validate(kind, value, nullptr));
        return status == Status::Ok ? borrow(index, arrayBytes<Element>(value)) : status;
    }

    template <typename Element>
    Status copyArray(std::uint32_t index, abi::ScalarKind kind, abi::Token owner) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto reader = [](void* cookie, abi::ArrayView value) noexcept -> abi::Status {
            const auto& target = *static_cast<const Target*>(cookie);
            return target.values.copyBytes(target.index, arrayBytes<Element>(value));
        };

        return static_cast<Status>(polyglue_array_read(owner, kind, reader, &target, nullptr));
    }

   private:
    struct Slot {
        std::unique_ptr<void, decltype(&std::free)> storage{nullptr, std::free};
        abi::BytesView view{};
        bool present = false;
    };

    explicit ByteValues(std::uint32_t count) : slots(count) {}

    template <typename Element>
    static abi::BytesView arrayBytes(abi::ArrayView value) noexcept {
        return {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)};
    }

    Status copyValue(std::uint32_t index, abi::ValueKind kind, abi::Token owner, decltype(&polyglue_value_read) read) noexcept {
        struct Target {
            ByteValues& values;
            std::uint32_t index;
        };

        Target target{*this, index};
        const auto reader = [](void* cookie, abi::BytesView value) noexcept -> abi::Status {
            const auto& target = *static_cast<const Target*>(cookie);
            return target.values.copyBytes(target.index, value);
        };

        return static_cast<Status>(read(owner, kind, reader, &target, nullptr));
    }

    Status copyBytes(std::uint32_t index, abi::BytesView value) noexcept {
        abi::BytesView output{};
        const auto status = allocate(index, value.size, output);

        if (status == Status::Ok && value.size != 0) {
            std::memcpy(slots[index].storage.get(), value.data, static_cast<std::size_t>(value.size));
        }

        return status;
    }

    Status reserve(std::uint32_t index, std::uint64_t size) const noexcept {
        if (index >= slots.size() || slots[index].present) {
            return Status::InvalidDescriptor;
        }

        if (size > abi::defaultMaxValueBytes || size > abi::defaultMaxConversionBytes - storedSize) {
            return Status::ResourceExhausted;
        }

        return Status::Ok;
    }

    void publish(std::uint32_t index, abi::BytesView view) noexcept {
        slots[index].view = view;
        slots[index].present = true;
        storedSize += view.size;
    }

    std::vector<Slot> slots;
    std::uint64_t storedSize = 0;
};

}  // namespace polyglue::detail

#endif
