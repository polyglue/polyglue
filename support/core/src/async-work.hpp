#ifndef POLYGLUE_ASYNC_WORK_HPP
#define POLYGLUE_ASYNC_WORK_HPP

#include <memory>
#include <utility>

#include "async-payload.hpp"
#include "provider.hpp"

namespace polyglue {

struct AsyncWork {
    AsyncWork(std::shared_ptr<Provider> binding, polyglue_async_entry callback) noexcept : provider(std::move(binding)), entry(callback) {}

    std::shared_ptr<Provider> provider;
    polyglue_async_entry entry;
    AsyncPayload arguments;
};

}  // namespace polyglue

#endif
