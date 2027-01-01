#ifndef POLYGLUE_ASYNC_PAYLOAD_HPP
#define POLYGLUE_ASYNC_PAYLOAD_HPP

#include <polyglue/bridge.h>

#include <utility>

namespace polyglue {

class AsyncPayload {
   public:
    AsyncPayload() = default;
    AsyncPayload(AsyncPayload&& other) noexcept : storedValue(other.release()) {}
    AsyncPayload(const AsyncPayload&) = delete;
    AsyncPayload& operator=(const AsyncPayload&) = delete;

    ~AsyncPayload() {
        reset();
    }

    void accept(abi::Payload& payload) noexcept {
        storedValue = std::exchange(payload, {});
    }

    abi::Payload release() noexcept {
        return std::exchange(storedValue, {});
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
    abi::Payload storedValue{};
};

}  // namespace polyglue

#endif
