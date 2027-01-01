#ifndef POLYGLUE_ASYNC_TICKET_HPP
#define POLYGLUE_ASYNC_TICKET_HPP

#include <cstdint>
#include <memory>

#include "async-operation.hpp"

namespace polyglue {

struct AsyncTicket {
    std::uint64_t context;
    std::shared_ptr<AsyncOperation> operation;
    bool reserved = false;
};

}  // namespace polyglue

#endif
