#ifndef POLYGLUE_RUNTIME_ERROR_HPP
#define POLYGLUE_RUNTIME_ERROR_HPP

#include <polyglue/abi.h>

#include <exception>

namespace polyglue {

class RuntimeError final : public std::exception {
   public:
    explicit RuntimeError(polyglue_status status) noexcept : storedStatus(status) {}
    polyglue_status status() const noexcept { return storedStatus; }

    const char* what() const noexcept override {
        const char* name = polyglue_status_name(storedStatus);
        return name != nullptr ? name : "UNKNOWN_STATUS";
    }

   private:
    polyglue_status storedStatus;
};

}  // namespace polyglue

#endif
