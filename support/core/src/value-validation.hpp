#ifndef POLYGLUE_VALUE_VALIDATION_HPP
#define POLYGLUE_VALUE_VALIDATION_HPP

#include <polyglue/value.h>

namespace polyglue {

class ValueValidation {
   public:
    static polyglue_status validatePayload(polyglue_value_kind kind, polyglue_bytes_view view) noexcept;
};

}  // namespace polyglue

#endif
