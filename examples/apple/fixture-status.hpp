#ifndef POLYGLUE_EXAMPLE_FIXTURE_STATUS_HPP
#define POLYGLUE_EXAMPLE_FIXTURE_STATUS_HPP

#include <polyglue/abi.h>

#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

namespace polyglue::example {

// A shared C fixture reports a status code, and the C++ static that wraps it for the managed checks throws that status to its caller.
class FixtureStatus {
   public:
    static void require(abi::Status status) {
        if (status != Status::Ok) {
            throw RuntimeError(static_cast<Status>(status));
        }
    }
};

}  // namespace polyglue::example

#endif
