#ifndef POLYGLUE_STREAM_QUEUE_HPP
#define POLYGLUE_STREAM_QUEUE_HPP

#include <polyglue/async.h>

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace polyglue {

// A ring of pending items in arrival order. Only prepare allocates, so an empty queue, a push after it, a pop and a swap never fail and a stream always ends or cancels.
class StreamQueue {
   public:
    bool empty() const noexcept { return storedCount == 0; }
    std::size_t size() const noexcept { return storedCount; }

    // Makes room for one more item. A failed allocation leaves the queue unchanged.
    void prepare() {
        if (storedCount != storedItems.size()) {
            return;
        }

        std::vector<abi::AsyncPayload> items(std::max(minimumItems, storedItems.size() * 2));

        for (std::size_t index = 0; index < storedCount; ++index) {
            items[index] = storedItems[(storedHead + index) % storedItems.size()];
        }

        storedItems.swap(items);
        storedHead = 0;
    }

    void push(const abi::AsyncPayload& item) noexcept {
        storedItems[(storedHead + storedCount) % storedItems.size()] = item;
        ++storedCount;
    }

    abi::AsyncPayload pop() noexcept {
        const auto item = std::exchange(storedItems[storedHead], {});
        storedHead = (storedHead + 1) % storedItems.size();
        --storedCount;
        return item;
    }

    void swap(StreamQueue& other) noexcept {
        storedItems.swap(other.storedItems);
        std::swap(storedHead, other.storedHead);
        std::swap(storedCount, other.storedCount);
    }

   private:
    static constexpr std::size_t minimumItems = 4;

    std::vector<abi::AsyncPayload> storedItems;
    std::size_t storedHead = 0;
    std::size_t storedCount = 0;
};

}  // namespace polyglue

#endif
