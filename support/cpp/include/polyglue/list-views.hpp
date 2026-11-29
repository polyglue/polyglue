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

    pg_status read(std::uint32_t index, pg_list_kind kind, pg_list_view& output) noexcept {
        if (values_ == nullptr || !values_->has(index)) {
            return PG_INVALID_ARGUMENT;
        }

        std::vector<pg_bytes_view> elements;
        const auto status = unpack(values_->view(index), kind, size_, elements);

        if (status != PG_OK || elements.empty()) {
            output = {};
            return status;
        }

        try {
            snapshots_.push_back(std::move(elements));
            const auto& snapshot = snapshots_.back();
            output = {snapshot.data(), snapshot.size()};
            return PG_OK;
        } catch (const std::bad_alloc&) {
            return PG_RESOURCE_EXHAUSTED;
        }
    }

    static pg_status unpack(pg_bytes_view packed, pg_list_kind kind, std::uint64_t& used, std::vector<pg_bytes_view>& elements) noexcept {
        struct Target {
            std::uint64_t& used;
            std::vector<pg_bytes_view>& elements;
        };

        Target target{used, elements};
        const auto reader = [](void* cookie, const pg_list_access* list) noexcept -> pg_status {
            auto& [used, elements] = *static_cast<Target*>(cookie);
            const auto count = pg_list_count(list);
            const auto bytes = count * sizeof(pg_bytes_view);

            if (used > PG_DEFAULT_MAX_CONVERSION_BYTES || bytes > PG_DEFAULT_MAX_CONVERSION_BYTES - used) {
                return PG_RESOURCE_EXHAUSTED;
            }

            try {
                elements.resize(static_cast<std::size_t>(count));
            } catch (const std::bad_alloc&) {
                return PG_RESOURCE_EXHAUSTED;
            }

            for (std::uint64_t index = 0; index < count; ++index) {
                const auto status = pg_list_get(list, index, &elements[index]);

                if (status != PG_OK) {
                    return status;
                }
            }

            used += bytes;
            return PG_OK;
        };
        return pg_list_unpack(kind, packed, reader, &target);
    }

   private:
    const ByteValues* values_;
    std::uint64_t size_;
    std::vector<std::vector<pg_bytes_view>> snapshots_;
};

}  // namespace polyglue

#endif
