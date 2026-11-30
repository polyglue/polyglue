#ifndef POLYGLUE_VALUE_VALIDATION_HPP
#define POLYGLUE_VALUE_VALIDATION_HPP

#include <polyglue/value.h>

namespace polyglue {

polyglue_status validate_value_payload(polyglue_value_kind kind, polyglue_bytes_view view) noexcept;

}

#endif
