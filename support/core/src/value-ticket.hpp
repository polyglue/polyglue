#ifndef POLYGLUE_VALUE_TICKET_HPP
#define POLYGLUE_VALUE_TICKET_HPP

#include <cstdint>
#include <memory>

namespace polyglue {

class ValueBuffer;

struct ValueTicket {
    std::uint64_t context;
    std::shared_ptr<ValueBuffer> value;
};

}  // namespace polyglue

#endif
