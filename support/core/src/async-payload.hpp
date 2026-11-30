#ifndef POLYGLUE_ASYNC_PAYLOAD_HPP
#define POLYGLUE_ASYNC_PAYLOAD_HPP

#include <polyglue/async.h>

#include <utility>

namespace polyglue {

class AsyncPayload {
   public:
    AsyncPayload() = default;
    AsyncPayload(const AsyncPayload&) = delete;
    AsyncPayload& operator=(const AsyncPayload&) = delete;

    ~AsyncPayload() {
        reset();
    }

    void accept(polyglue_async_payload& payload) noexcept {
        storedValue = std::exchange(payload, {});
    }

    void swap(AsyncPayload& other) noexcept {
        std::swap(storedValue, other.storedValue);
    }

    void reset() noexcept {
        const auto value = std::exchange(storedValue, {});

        if (value.destroy != nullptr) {
            value.destroy(value.data);
        }
    }

    const void* data() const noexcept {
        return storedValue.data;
    }

   private:
    polyglue_async_payload storedValue{};
};

}  // namespace polyglue

#endif
