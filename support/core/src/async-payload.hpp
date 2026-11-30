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
        stored_value = std::exchange(payload, {});
    }

    void swap(AsyncPayload& other) noexcept {
        std::swap(stored_value, other.stored_value);
    }

    void reset() noexcept {
        const auto value = std::exchange(stored_value, {});

        if (value.destroy != nullptr) {
            value.destroy(value.data);
        }
    }

    const void* data() const noexcept {
        return stored_value.data;
    }

   private:
    polyglue_async_payload stored_value{};
};

}  // namespace polyglue

#endif
