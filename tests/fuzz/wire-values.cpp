#include <polyglue/abi.h>
#include <polyglue/bridge.h>
#include <polyglue/error-details.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <polyglue/c/value-type.hpp>
#include <polyglue/wire/value-type.hpp>
#include <vector>

#include "fuzz-input.hpp"
#include "order-builder.hpp"
#include "order-values.hpp"

namespace polyglue::fuzz {

// Reads a block of bytes that a hostile language wrote. A block fails with a typed status or gives a value that survives a round trip, and a valid block fails once a byte is missing.
class WireValues {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        if (const auto order = read<Order>(data, size)) {
            crossBack(*order);
        }

        FuzzInput input(data, size);
        const OrderBuilder builder(input);
        const auto view = builder.view();
        polyglue_payload value{};

        if (c::ValueType<Order>::read(&view, &value, nullptr) == POLYGLUE_OK) {
            const Payload owned(value.data, value.destroy);
            crossBack(*static_cast<const Order*>(value.data));
        }
    }

   private:
    using Order = OrderValues::Order;
    using Payload = std::unique_ptr<void, polyglue_destroy>;

    static void crossBack(const Order& order) {
        auto source = order;
        polyglue_bytes_view view{};
        polyglue_payload memory{};
        FuzzInput::require(wire::ValueType<Order>::write(&source, &view, &memory, nullptr) == POLYGLUE_OK, "a value crosses back");
        const Payload held(memory.data, memory.destroy);
        const std::vector<std::uint8_t> block(view.data, view.data + view.size);
        const auto again = read<Order>(block.data(), block.size());
        FuzzInput::require(again != nullptr && *again == order, "a value survives a round trip");
        FuzzInput::require(read<Order>(block.data(), block.size() - 1) == nullptr, "a block without its last byte is refused");
    }

    template <typename T>
    static std::shared_ptr<const T> read(const std::uint8_t* data, std::size_t size) {
        const polyglue_bytes_view view{data, size};
        polyglue_payload value{};
        polyglue_error_details* details = nullptr;
        const auto status = wire::ValueType<T>::read(&view, &value, &details);

        if (status == POLYGLUE_OK) {
            const std::shared_ptr<void> owned(value.data, value.destroy);
            return std::static_pointer_cast<const T>(owned);
        }

        FuzzInput::require(status == POLYGLUE_INVALID_DESCRIPTOR || status == POLYGLUE_RESOURCE_EXHAUSTED, "a refused block has a typed status");
        polyglue_error_details_destroy(details);
        return nullptr;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::WireValues::check(data, size);
    return 0;
}
