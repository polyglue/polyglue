#ifndef POLYGLUE_VALUE_VALIDATION_HPP
#define POLYGLUE_VALUE_VALIDATION_HPP

#include <polyglue/value.h>

namespace polyglue {

pg_status validate_value_payload(pg_value_kind kind, pg_bytes_view view) noexcept;

}

#endif
