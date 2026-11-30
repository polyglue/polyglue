#ifndef POLYGLUE_RUNTIME_ERROR_HPP
#define POLYGLUE_RUNTIME_ERROR_HPP

#include <polyglue/abi.h>

#include <exception>

namespace polyglue {

class RuntimeError final : public std::exception {
   public:
    explicit RuntimeError(pg_status status) noexcept : status_(status) {}
    pg_status status() const noexcept { return status_; }

    const char* what() const noexcept override {
        const char* name = pg_status_name(status_);
        return name != nullptr ? name : "UNKNOWN_STATUS";
    }

   private:
    pg_status status_;
};

}  // namespace polyglue

#endif
