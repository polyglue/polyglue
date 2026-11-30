#ifndef POLYGLUE_LIST_VIEWS_HPP
#define POLYGLUE_LIST_VIEWS_HPP

#include <cstddef>
#include <cstdint>
#include <new>
#include <polyglue/byte-values.hpp>
#include <utility>
#include <vector>

namespace polyglue {

class ListViews {
   public:
    explicit ListViews(const ByteValues* values) noexcept : values_(values), size_(values == nullptr ? 0 : values->size()) {}

    polyglue_status read(std::uint32_t index, polyglue_list_kind kind, polyglue_list_view& output) noexcept {
        if (values_ == nullptr || !values_->has(index)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        std::vector<polyglue_bytes_view> elements;
        const auto status = unpack(values_->view(index), kind, size_, elements);

        if (status != POLYGLUE_OK || elements.empty()) {
            output = {};
            return status;
        }

        try {
            snapshots_.push_back(std::move(elements));
            const auto& snapshot = snapshots_.back();
            output = {snapshot.data(), snapshot.size()};
            return POLYGLUE_OK;
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }

    static polyglue_status unpack(polyglue_bytes_view packed, polyglue_list_kind kind, std::uint64_t& used, std::vector<polyglue_bytes_view>& elements) noexcept {
        struct Target {
            std::uint64_t& used;
            std::vector<polyglue_bytes_view>& elements;
        };

        Target target{used, elements};
        const auto reader = [](void* cookie, const polyglue_list_access* list) noexcept -> polyglue_status {
            auto& [used, elements] = *static_cast<Target*>(cookie);
            const auto count = polyglue_list_count(list);
            const auto bytes = count * sizeof(polyglue_bytes_view);

            if (used > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES || bytes > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES - used) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }

            try {
                elements.resize(static_cast<std::size_t>(count));
            } catch (const std::bad_alloc&) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }

            for (std::uint64_t index = 0; index < count; ++index) {
                const auto status = polyglue_list_get(list, index, &elements[index]);

                if (status != POLYGLUE_OK) {
                    return status;
                }
            }

            used += bytes;
            return POLYGLUE_OK;
        };
        return polyglue_list_unpack(kind, packed, reader, &target);
    }

   private:
    const ByteValues* values_;
    std::uint64_t size_;
    std::vector<std::vector<polyglue_bytes_view>> snapshots_;
};

}  // namespace polyglue

#endif
