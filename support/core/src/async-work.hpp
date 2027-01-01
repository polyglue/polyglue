#ifndef POLYGLUE_ASYNC_WORK_HPP
#define POLYGLUE_ASYNC_WORK_HPP

#include <memory>
#include <utility>
#include <vector>

#include "async-payload.hpp"
#include "provider.hpp"
#include "resource-reservation.hpp"

namespace polyglue {

struct AsyncWork {
    AsyncWork(std::shared_ptr<Provider> binding, const abi::AbiHeader* view, abi::AsyncEntry callback) noexcept : provider(std::move(binding)), table(view), entry(callback) {}
    explicit AsyncWork(Status creation) noexcept : failure(creation) {}

    // Without a provider, the creation of the service failed. The operation then ends with the status of that failure, and the arguments are its error details.
    std::shared_ptr<Provider> provider;
    Status failure = Status::Ok;
    // The table of the interface the call names, which is a base view for a provider of a derived interface.
    const abi::AbiHeader* table = nullptr;
    abi::AsyncEntry entry = nullptr;
    // The arguments count as queued until they are destroyed, so they are declared after their reservation.
    ResourceReservation queued;
    AsyncPayload arguments;
    // The memory that C code borrows until it ends the call.
    std::vector<AsyncPayload> kept;
};

}  // namespace polyglue

#endif
