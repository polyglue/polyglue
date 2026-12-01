#include <polyglue/abi.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <polyglue/status-code.hpp>

#include "fuzz-input.hpp"

namespace polyglue::fuzz {

// Decodes any 32-bit code as a status: a code inside the ABI range keeps its value and name, and any other code becomes the internal error and has no name.
class StatusCodes {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        FuzzInput input(data, size);
        const auto code = input.word();
        const auto status = StatusCode::from(code);
        const auto* name = polyglue_status_name(code);

        if (code <= POLYGLUE_STATUS_LAST) {
            FuzzInput::require(StatusCode::code(status) == code, "a code in range keeps its value");
            FuzzInput::require(name != nullptr && std::strlen(name) != 0, "a code in range has its own name");
            return;
        }

        FuzzInput::require(status == Status::InternalError && name == nullptr, "a code out of range is an internal error with no name");
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::StatusCodes::check(data, size);
    return 0;
}
