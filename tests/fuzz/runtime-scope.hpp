#ifndef POLYGLUE_FUZZ_RUNTIME_SCOPE_HPP
#define POLYGLUE_FUZZ_RUNTIME_SCOPE_HPP

#include <polyglue/service.h>

#include "fuzz-input.hpp"

namespace polyglue::fuzz {

// The process runtime context lives as long as the process, so every input copies values into one scope without reopening a context.
class RuntimeScope {
   public:
    static polyglue_token context() {
        static const polyglue_token scope = open();
        return scope;
    }

   private:
    static polyglue_token open() {
        polyglue_token scope{};
        FuzzInput::require(polyglue_runtime_context(&scope, nullptr) == POLYGLUE_OK, "the process runtime opens");
        return scope;
    }
};

}  // namespace polyglue::fuzz

#endif
