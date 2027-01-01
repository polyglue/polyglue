#ifndef POLYGLUE_PYTHON_ATTACHMENT_HPP
#define POLYGLUE_PYTHON_ATTACHMENT_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <cstdint>
#include <polyglue/host-attachment.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>

namespace polyglue::python {

// The one attachment of the Python interpreter in the process runtime, which owns what Python implements and holds.
class Attachment {
   public:
    static abi::Token token() {
        abi::Token token{};
        require(stored().scope(nullptr, token));
        return token;
    }

    // A call through a held ticket fails once Python closes.
    static void hold(abi::Token ticket) { detail::Runtime::hold(ticket, token()); }

    static void close(std::uint64_t timeoutMilliseconds) { require(stored().close(timeoutMilliseconds)); }

   private:
    static void require(Status status) {
        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    // Python knows the threads that have a thread state of its interpreter.
    static std::uint8_t POLYGLUE_CALL isCurrent(void*) noexcept { return PyGILState_GetThisThreadState() != nullptr ? 1 : 0; }

    static detail::HostAttachment& stored() noexcept {
        static detail::HostAttachment attachment(isCurrent);
        return attachment;
    }
};

}  // namespace polyglue::python

#endif
