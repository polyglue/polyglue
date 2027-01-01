#include <polyglue/abi.h>
#include <polyglue/bridge.h>
#include <polyglue/error-details.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <polyglue/c/value-type.hpp>

#include "fuzz-input.hpp"
#include "order-builder.hpp"
#include "order-values.hpp"

namespace polyglue::fuzz {

// Reads the C value of a record that a hostile caller built, which fails with a typed status exactly when a part of it is wrong, and writes each accepted value back to C, where it reads as the same value.
class CValues {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        FuzzInput input(data, size);
        const OrderBuilder builder(input);
        const auto order = read(builder.view(), builder.valid());

        if (order == nullptr) {
            return;
        }

        auto source = *order;
        OrderValues::OrderView view{};
        polyglue_payload memory{};
        FuzzInput::require(Type::write(&source, &view, &memory, nullptr) == POLYGLUE_OK && memory.data != nullptr, "an accepted value crosses back");
        const Payload held(memory.data, memory.destroy);
        const auto again = read(view, true);
        FuzzInput::require(*again == *order, "a value survives a round trip");
    }

   private:
    using Type = c::ValueType<OrderValues::Order>;
    using Payload = std::unique_ptr<void, polyglue_destroy>;

    static std::shared_ptr<const OrderValues::Order> read(const OrderValues::OrderView& view, bool valid) {
        polyglue_payload value{};
        polyglue_error_details* details = nullptr;
        const auto status = Type::read(&view, &value, &details);
        FuzzInput::require((status == POLYGLUE_OK) == valid, "a value is accepted exactly when every part of it is valid");

        if (status == POLYGLUE_OK) {
            const std::shared_ptr<void> owned(value.data, value.destroy);
            return std::static_pointer_cast<const OrderValues::Order>(owned);
        }

        FuzzInput::require(status == POLYGLUE_INVALID_DESCRIPTOR || status == POLYGLUE_RESOURCE_EXHAUSTED, "a refused value has a typed status");
        FuzzInput::require(value.data == nullptr && polyglue_error_details_code(details) == status, "a refused value gives only its error details");
        polyglue_error_details_destroy(details);
        return nullptr;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::CValues::check(data, size);
    return 0;
}
