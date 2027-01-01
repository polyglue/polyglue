#ifndef POLYGLUE_C_MEMORY_HPP
#define POLYGLUE_C_MEMORY_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <polyglue/limits.hpp>
#include <polyglue/owner.hpp>
#include <utility>
#include <vector>

namespace polyglue::c {

// The memory and the tickets that the C values of one call or one result borrow from.
class Memory {
   public:
    template <typename Item>
    Item* allocate(std::size_t count) {
        limits.items(count, sizeof(Item));
        return block<Item>(count);
    }

    // Memory whose size the caller already counted.
    template <typename Item>
    Item* block(std::size_t count) {
        if (count == 0) {
            return nullptr;
        }

        storedBlocks.push_back(std::make_unique<std::byte[]>(count * sizeof(Item)));
        return reinterpret_cast<Item*>(storedBlocks.back().get());
    }

    // Keeps a ticket, or a representation that an adapter made.
    template <typename Value>
    const Value& keep(Value value) {
        auto kept = std::make_shared<const Value>(std::move(value));
        storedValues.push_back(kept);
        return *kept;
    }

    detail::Limits limits;

   private:
    std::vector<std::unique_ptr<std::byte[]>> storedBlocks;
    std::vector<std::shared_ptr<const void>> storedValues;
};

}  // namespace polyglue::c

#endif
