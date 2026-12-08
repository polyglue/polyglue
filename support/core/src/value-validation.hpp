#ifndef POLYGLUE_VALUE_VALIDATION_HPP
#define POLYGLUE_VALUE_VALIDATION_HPP

#include <polyglue/value.h>

#include <polyglue/status.hpp>

namespace polyglue {

class ValueValidation {
   public:
    static Status validatePayload(abi::ValueKind kind, abi::BytesView view) noexcept;
};

}  // namespace polyglue

#endif
