#ifndef POLYGLUE_ASYNC_START_HPP
#define POLYGLUE_ASYNC_START_HPP

#include <polyglue/abi.h>

#include <exception>

namespace polyglue::detail {

// The provider call this thread is starting. An exception destroys the completion of the call before a handler can read its message, so that completion leaves its handles here, and the handler ends the operation with the message.
class AsyncStart {
   public:
    explicit AsyncStart(abi::Token execution) noexcept : storedOuter(innermost), storedExecution(execution), storedExceptions(std::uncaught_exceptions()) { innermost = this; }
    AsyncStart(const AsyncStart&) = delete;
    AsyncStart& operator=(const AsyncStart&) = delete;

    ~AsyncStart() { innermost = storedOuter; }

    // True once an exception destroyed the completion, whose handles then belong to this call.
    [[nodiscard]] bool abandoned() const noexcept { return storedAbandoned; }

    // A completion that another thread or a later call destroys ends its operation itself.
    static bool abandon(abi::Token execution) noexcept {
        auto* start = innermost;

        if (start == nullptr || start->storedExecution.context != execution.context || start->storedExecution.ticket != execution.ticket || std::uncaught_exceptions() <= start->storedExceptions) {
            return false;
        }

        start->storedAbandoned = true;
        return true;
    }

   private:
    static inline thread_local AsyncStart* innermost = nullptr;

    AsyncStart* storedOuter;
    abi::Token storedExecution;
    int storedExceptions;
    bool storedAbandoned = false;
};

}  // namespace polyglue::detail

#endif
