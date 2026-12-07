#ifndef POLYGLUE_EXAMPLE_FIXTURE_STATUS_HPP
#define POLYGLUE_EXAMPLE_FIXTURE_STATUS_HPP

#include <polyglue/abi.h>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status-code.hpp>

namespace polyglue::example {

// A shared C fixture reports a status code, and the C++ static that wraps it for the managed checks throws that status to its caller.
class FixtureStatus {
   public:
    static void require(polyglue_status status) {
        if (status != POLYGLUE_OK) {
            throw RuntimeError(StatusCode::from(status));
        }
    }
};

}  // namespace polyglue::example

#endif
