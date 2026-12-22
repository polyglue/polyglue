#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "fuzz-input.hpp"
#include "runtime-scope.hpp"

namespace polyglue::fuzz {

// Copies arbitrary bytes under every value kind, known or not, and requires the validated kinds to read back unchanged and the others to be rejected without a ticket.
class ByteValues {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        FuzzInput input(data, size);
        const polyglue_value_kind kind = input.byte() % 5;
        const polyglue_bytes_view view{input.rest(), input.remaining()};
        const auto validated = polyglue_value_validate(kind, view, nullptr);
        polyglue_token owner{};
        const auto copied = polyglue_value_copy(RuntimeScope::context(), kind, view, &owner, nullptr);
        FuzzInput::require(copied == validated, "a copy accepts exactly what validation accepts");

        if (copied != POLYGLUE_OK) {
            FuzzInput::require(owner.ticket == 0, "a rejected copy publishes nothing");
            return;
        }

        FuzzInput::require(kind == POLYGLUE_VALUE_BYTES || kind == POLYGLUE_VALUE_UTF8, "only declared kinds are copied");
        Expected expected{view, false};
        FuzzInput::require(polyglue_value_read(owner, kind, compare, &expected, nullptr) == POLYGLUE_OK && expected.matched, "the value reads back unchanged");
        const auto other = kind == POLYGLUE_VALUE_BYTES ? POLYGLUE_VALUE_UTF8 : POLYGLUE_VALUE_BYTES;
        FuzzInput::require(polyglue_value_read(owner, other, compare, &expected, nullptr) != POLYGLUE_OK, "a value is read only as its own kind");
        FuzzInput::require(polyglue_value_release(owner, nullptr) == POLYGLUE_OK, "the value releases once");
        FuzzInput::require(polyglue_value_release(owner, nullptr) != POLYGLUE_OK, "a released value is stale");
    }

   private:
    struct Expected {
        polyglue_bytes_view view;
        bool matched;
    };

    static polyglue_status POLYGLUE_CALL compare(void* cookie, polyglue_bytes_view view) {
        auto& expected = *static_cast<Expected*>(cookie);
        expected.matched = view.size == expected.view.size && (view.size == 0 || std::memcmp(view.data, expected.view.data, view.size) == 0);
        return POLYGLUE_OK;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::ByteValues::check(data, size);
    return 0;
}
