#ifndef POLYGLUE_RUNTIME_ERROR_HPP
#define POLYGLUE_RUNTIME_ERROR_HPP

#include <polyglue/abi.h>
#include <polyglue/status-code.hpp>
#include <polyglue/status.hpp>

#include <exception>

namespace polyglue {

class RuntimeError final : public std::exception {
   public:
    explicit RuntimeError(Status status) noexcept : storedStatus(status) {}
    Status status() const noexcept { return storedStatus; }

    const char* what() const noexcept override {
        const char* name = polyglue_status_name(StatusCode::code(storedStatus));
        return name != nullptr ? name : "UNKNOWN_STATUS";
    }

   private:
    Status storedStatus;
};

}  // namespace polyglue

#endif
