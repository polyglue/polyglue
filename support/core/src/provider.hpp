#ifndef POLYGLUE_PROVIDER_HPP
#define POLYGLUE_PROVIDER_HPP

#include <polyglue/abi.h>

#include <memory>

#include "context.hpp"

namespace polyglue {

class Provider {
   public:
    Provider(std::shared_ptr<Context> context, pg_provider_descriptor descriptor);
    ~Provider();

    Provider(const Provider&) = delete;
    Provider& operator=(const Provider&) = delete;

    void accept() noexcept;
    const pg_provider_descriptor& descriptor() const noexcept;

   private:
    std::shared_ptr<Context> context_;
    pg_provider_descriptor descriptor_;
    bool accepted_ = false;
};

}  // namespace polyglue

#endif
