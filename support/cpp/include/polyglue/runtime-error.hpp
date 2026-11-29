#ifndef POLYGLUE_RUNTIME_ERROR_HPP
#define POLYGLUE_RUNTIME_ERROR_HPP

#include <polyglue/abi.h>

#include <exception>

namespace polyglue {

class RuntimeError final : public std::exception {
   public:
    explicit RuntimeError(pg_status status) noexcept : status_(status) {}
    pg_status status() const noexcept { return status_; }
    const char* what() const noexcept override { return "PolyGlue runtime operation failed"; }

   private:
    pg_status status_;
};

}  // namespace polyglue

#endif
