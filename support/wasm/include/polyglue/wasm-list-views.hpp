#ifndef POLYGLUE_WASM_LIST_VIEWS_HPP
#define POLYGLUE_WASM_LIST_VIEWS_HPP

#include <cstddef>
#include <cstdint>
#include <new>
#include <polyglue/byte-values.hpp>
#include <utility>
#include <vector>

namespace polyglue::wasm {

class ListViews {
   public:
    explicit ListViews(const ByteValues* values) noexcept : values_(values), size_(values == nullptr ? 0 : values->size()) {}

    pg_status read(std::uint32_t index, pg_list_kind kind, pg_list_view& output) noexcept {
        if (values_ == nullptr || !values_->has(index)) {
            return PG_INVALID_ARGUMENT;
        }

        struct Target {
            ListViews& lists;
            pg_list_view& output;
        };

        Target target{*this, output};
        const auto reader = [](void* cookie, const pg_list_access* list) noexcept -> pg_status {
            auto& target = *static_cast<Target*>(cookie);
            return target.lists.snapshot(list, target.output);
        };
        return pg_list_unpack(kind, values_->view(index), reader, &target);
    }

   private:
    pg_status snapshot(const pg_list_access* list, pg_list_view& output) noexcept {
        static_assert(sizeof(pg_bytes_view) == 16);
        const auto count = pg_list_count(list);

        if (count == 0) {
            output = {};
            return PG_OK;
        }

        const auto bytes = count * sizeof(pg_bytes_view);

        if (bytes > PG_DEFAULT_MAX_CONVERSION_BYTES - size_) {
            return PG_RESOURCE_EXHAUSTED;
        }

        try {
            std::vector<pg_bytes_view> elements(static_cast<std::size_t>(count));

            for (std::uint64_t index = 0; index < count; ++index) {
                const auto status = pg_list_get(list, index, &elements[index]);

                if (status != PG_OK) {
                    return status;
                }
            }

            snapshots_.push_back(std::move(elements));
            size_ += bytes;
            output = {snapshots_.back().data(), count};
            return PG_OK;
        } catch (const std::bad_alloc&) {
            return PG_RESOURCE_EXHAUSTED;
        }
    }

    const ByteValues* values_;
    std::uint64_t size_;
    std::vector<std::vector<pg_bytes_view>> snapshots_;
};

}  // namespace polyglue::wasm

#endif
