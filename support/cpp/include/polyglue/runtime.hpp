#ifndef POLYGLUE_RUNTIME_HPP
#define POLYGLUE_RUNTIME_HPP

#include <polyglue/service.h>

#include <polyglue/runtime-call.hpp>
#include <polyglue/status.hpp>

namespace polyglue::detail {

// The process runtime is created by the first call that needs it and is never closed, so its context needs no release.
class Runtime {
   public:
    Runtime() = delete;

    static abi::Token context() {
        abi::Token token{};
        RuntimeCall runtime;
        runtime.require(polyglue_runtime_context(&token, runtime.details()));

        return token;
    }
};

}  // namespace polyglue::detail

#endif
