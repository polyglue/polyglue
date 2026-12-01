#ifndef POLYGLUE_DATA_REF_ABI_HPP
#define POLYGLUE_DATA_REF_ABI_HPP

#include <polyglue/abi.h>

#include <polyglue/data-ref.hpp>

namespace polyglue::detail {

// Generated glue converts a DataRef to and from a C data ticket, which application code never sees.
class DataRefAbi {
   public:
    DataRefAbi() = delete;

    static DataRef retain(polyglue_token owner) { return DataRef::retain(owner); }

    static polyglue_token token(const DataRef& value) noexcept { return value.storedToken; }
};

}  // namespace polyglue::detail

#endif
