#ifndef POLYGLUE_WEAK_TICKET_HPP
#define POLYGLUE_WEAK_TICKET_HPP

#include <cstdint>
#include <memory>

#include "async-payload.hpp"
#include "attachment.hpp"
#include "provider.hpp"

namespace polyglue {

// An object that lives on its own and gives a new owner while it lives.
struct WeakSource {
    AsyncPayload object;
    abi::WeakLock lock = nullptr;
};

// A weak ticket names a provider without keeping it alive, so its upgrade succeeds only while some owner still holds the provider.
struct WeakTicket {
    std::uint64_t context;
    std::weak_ptr<Provider> provider;
    std::shared_ptr<WeakSource> source{};
    std::shared_ptr<Attachment> holder{};
};

}  // namespace polyglue

#endif
