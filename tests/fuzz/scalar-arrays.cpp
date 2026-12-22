#include <polyglue/array.h>
#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "fuzz-input.hpp"
#include "runtime-scope.hpp"

namespace polyglue::fuzz {

// Validates and copies arrays of every scalar kind from any offset, so a misaligned view, an oversized count or an invalid bool or float is rejected and an accepted array reads back unchanged.
class ScalarArrays {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        FuzzInput input(data, size);
        const polyglue_scalar_kind kind = input.byte() % 16;
        const auto shift = input.byte() % 8;
        const auto claimed = input.word() % 4096;
        storage.assign(input.remaining() + 8, 0);
        std::memcpy(storage.data() + shift, input.rest(), input.remaining());
        const auto width = widthOf(kind);
        const std::uint64_t count = width == 0 ? claimed : (claimed < input.remaining() / width ? claimed : input.remaining() / width);
        const polyglue_array_view view{storage.data() + shift, count};
        const auto validated = polyglue_array_validate(kind, view, nullptr);
        polyglue_token owner{};
        const auto copied = polyglue_array_copy(RuntimeScope::context(), kind, view, &owner, nullptr);
        FuzzInput::require(copied == validated, "a copy accepts exactly what validation accepts");

        if (copied != POLYGLUE_OK) {
            FuzzInput::require(owner.ticket == 0, "a rejected copy publishes nothing");
            return;
        }

        Expected expected{view, width, false};
        FuzzInput::require(polyglue_array_read(owner, kind, compare, &expected, nullptr) == POLYGLUE_OK && expected.matched, "the array reads back unchanged");
        FuzzInput::require(polyglue_value_release(owner, nullptr) == POLYGLUE_OK, "the array releases once");
    }

   private:
    struct Expected {
        polyglue_array_view view;
        std::size_t width;
        bool matched;
    };

    static inline std::vector<std::uint8_t> storage;

    static std::size_t widthOf(polyglue_scalar_kind kind) {
        switch (kind) {
            case POLYGLUE_SCALAR_BOOL:
            case POLYGLUE_SCALAR_I8:
            case POLYGLUE_SCALAR_U8:
                return 1;
            case POLYGLUE_SCALAR_I16:
            case POLYGLUE_SCALAR_U16:
                return 2;
            case POLYGLUE_SCALAR_I32:
            case POLYGLUE_SCALAR_U32:
            case POLYGLUE_SCALAR_F32:
                return 4;
            case POLYGLUE_SCALAR_I64:
            case POLYGLUE_SCALAR_U64:
            case POLYGLUE_SCALAR_F64:
                return 8;
            default:
                return 0;
        }
    }

    static polyglue_status POLYGLUE_CALL compare(void* cookie, polyglue_array_view view) {
        auto& expected = *static_cast<Expected*>(cookie);
        const auto bytes = static_cast<std::size_t>(view.count) * expected.width;
        expected.matched = view.count == expected.view.count && (bytes == 0 || std::memcmp(view.data, expected.view.data, bytes) == 0);
        return POLYGLUE_OK;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::ScalarArrays::check(data, size);
    return 0;
}
