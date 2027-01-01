#ifndef POLYGLUE_TEXT_HPP
#define POLYGLUE_TEXT_HPP

#include <polyglue/value.h>

#include <cstdint>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string_view>

namespace polyglue::detail {

// Text crosses only as valid UTF-8.
class Text {
   public:
    static void require(std::string_view text) {
        const abi::BytesView view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};

        if (polyglue_value_validate(abi::valueUtf8, view, nullptr) != Status::Ok) {
            throw RuntimeError(Status::InvalidArgument);
        }
    }
};

}  // namespace polyglue::detail

#endif
