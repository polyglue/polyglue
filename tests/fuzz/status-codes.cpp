#include <polyglue/abi.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "fuzz-input.hpp"

namespace polyglue::fuzz {

// Names any 32-bit status word: a code inside the ABI range has its own name, and any other code has none.
class StatusCodes {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        FuzzInput input(data, size);
        const auto code = input.word();
        const auto* name = polyglue_status_name(code);

        if (code <= POLYGLUE_STATUS_LAST) {
            FuzzInput::require(name != nullptr && std::strlen(name) != 0, "a code in range has its own name");
            return;
        }

        FuzzInput::require(name == nullptr, "a code out of range has no name");
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::StatusCodes::check(data, size);
    return 0;
}
