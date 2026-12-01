#ifndef POLYGLUE_RUNTIME_ERROR_HPP
#define POLYGLUE_RUNTIME_ERROR_HPP

#include <polyglue/abi.h>

#include <exception>
#include <polyglue/error-details.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/status.hpp>
#include <utility>

namespace polyglue {

class RuntimeError final : public std::exception {
   public:
    explicit RuntimeError(Status status) noexcept : storedStatus(status) {}

    RuntimeError(Status status, ErrorDetails details) : storedStatus(status), storedDetails(std::move(details)) {}

    Status status() const noexcept {
        return storedStatus;
    }

    const ErrorDetails& details() const noexcept {
        return storedDetails;
    }

    // The safe message explains the failure when the failing side published one, and the status name stands in otherwise.
    const char* what() const noexcept override {
        if (!storedDetails.message().empty()) {
            return storedDetails.message().c_str();
        }

        const char* name = polyglue_status_name(StatusCode::code(storedStatus));
        return name != nullptr ? name : "UNKNOWN_STATUS";
    }

   private:
    Status storedStatus;
    ErrorDetails storedDetails;
};

}  // namespace polyglue

#endif
