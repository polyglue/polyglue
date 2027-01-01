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

    // The attachment of the C and C++ code of the app. The first use opens it, and ServiceRegistry::close closes it.
    static abi::Token attachment() {
        abi::Token token{};
        RuntimeCall runtime;
        runtime.require(polyglue_runtime_attachment(&token, runtime.details()));

        return token;
    }

    // A host holds every ticket it keeps, so a call through one fails once the host closes. A context the application opened itself has no attachment and closes on its own.
    static void hold(abi::Token ticket) {
        if (belongs(ticket)) {
            hold(ticket, attachment());
        }
    }

    static void hold(abi::Token ticket, abi::Token attachment) {
        RuntimeCall runtime;
        runtime.require(polyglue_attachment_hold(attachment, ticket, runtime.details()));
    }

   private:
    static bool belongs(abi::Token ticket) {
        static const auto process = context().context;
        return ticket.context == process;
    }
};

}  // namespace polyglue::detail

#endif
