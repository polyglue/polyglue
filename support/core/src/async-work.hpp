#ifndef POLYGLUE_ASYNC_WORK_HPP
#define POLYGLUE_ASYNC_WORK_HPP

#include <memory>
#include <utility>

#include "async-payload.hpp"
#include "provider.hpp"

namespace polyglue {

struct AsyncWork {
    AsyncWork(std::shared_ptr<Provider> binding, const abi::AbiHeader* view, abi::AsyncEntry callback) noexcept : provider(std::move(binding)), table(view), entry(callback) {}

    std::shared_ptr<Provider> provider;
    // The table of the interface the call names, which is a base view for a provider of a derived interface.
    const abi::AbiHeader* table;
    abi::AsyncEntry entry;
    AsyncPayload arguments;
};

}  // namespace polyglue

#endif
