#ifndef POLYGLUE_DATA_REF_ABI_HPP
#define POLYGLUE_DATA_REF_ABI_HPP

#include <polyglue/data.h>

#include <polyglue/data-ref.hpp>
#include <polyglue/owner.hpp>

namespace polyglue::detail {

using DataOwner = Ticket<polyglue_data_retain, polyglue_data_release>;

// Moves shared buffers to and from the tickets of the C ABI.
class DataRefAbi {
   public:
    static DataRef retain(abi::Token owner) { return DataRef::retain(owner); }
    static abi::Token token(const DataRef& value) noexcept { return value.storedToken; }
};

}  // namespace polyglue::detail

#endif
