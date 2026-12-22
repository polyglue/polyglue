#ifndef POLYGLUE_LIST_VIEWS_HPP
#define POLYGLUE_LIST_VIEWS_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <utility>
#include <vector>

namespace polyglue::detail {

class ListViews {
   public:
    explicit ListViews(const ByteValues* values) noexcept : storedValues(values), storedSize(values == nullptr ? 0 : values->size()) {}

    Status read(std::uint32_t index, abi::ListKind kind, abi::ListView& output) noexcept {
        if (storedValues == nullptr || !storedValues->has(index)) {
            return Status::InvalidArgument;
        }

        std::vector<abi::BytesView> elements;
        const auto status = unpack(storedValues->view(index), kind, storedSize, elements);

        if (status != Status::Ok || elements.empty()) {
            output = {};
            return status;
        }

        try {
            snapshots.push_back(std::move(elements));
            const auto& snapshot = snapshots.back();
            output = {snapshot.data(), snapshot.size()};
            return Status::Ok;
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }
    }

    // Keeps a decoded value, such as the elements of a packed record list, alive as long as these views.
    Status keep(std::shared_ptr<void> value) noexcept {
        try {
            retained.push_back(std::move(value));
            return Status::Ok;
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }
    }

    static Status unpack(abi::BytesView packed, abi::ListKind kind, std::uint64_t& used, std::vector<abi::BytesView>& elements) noexcept {
        struct Target {
            std::uint64_t& used;
            std::vector<abi::BytesView>& elements;
        };

        Target target{used, elements};
        const auto reader = [](void* cookie, const abi::ListAccess* list) noexcept -> abi::Status {
            auto& [used, elements] = *static_cast<Target*>(cookie);
            const auto count = polyglue_list_count(list);
            const auto bytes = count * sizeof(abi::BytesView);

            if (used > abi::defaultMaxConversionBytes || bytes > abi::defaultMaxConversionBytes - used) {
                return Status::ResourceExhausted;
            }

            try {
                elements.resize(static_cast<std::size_t>(count));
            } catch (const std::bad_alloc&) {
                return Status::ResourceExhausted;
            }

            for (std::uint64_t index = 0; index < count; ++index) {
                const auto status = static_cast<Status>(polyglue_list_get(list, index, &elements[index], nullptr));

                if (status != Status::Ok) {
                    return status;
                }
            }

            used += bytes;
            return Status::Ok;
        };
        return static_cast<Status>(polyglue_list_unpack(kind, packed, reader, &target, nullptr));
    }

   private:
    const ByteValues* storedValues;
    std::uint64_t storedSize;
    std::vector<std::vector<abi::BytesView>> snapshots;
    std::vector<std::shared_ptr<void>> retained;
};

}  // namespace polyglue::detail

#endif
