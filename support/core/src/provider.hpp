#ifndef POLYGLUE_PROVIDER_HPP
#define POLYGLUE_PROVIDER_HPP

#include <polyglue/abi.h>

#include <memory>

#include "attachment.hpp"
#include "context.hpp"

namespace polyglue {

class Provider {
   public:
    Provider(std::shared_ptr<Context> context, std::shared_ptr<Attachment> attachment, pg_provider_descriptor descriptor);
    ~Provider();

    Provider(const Provider&) = delete;
    Provider& operator=(const Provider&) = delete;

    void accept() noexcept;
    const pg_provider_descriptor& descriptor() const noexcept;
    Attachment* attachment() const noexcept;

   private:
    std::shared_ptr<Context> context_;
    std::shared_ptr<Attachment> attachment_;
    pg_provider_descriptor descriptor_;
    bool accepted_ = false;
};

}  // namespace polyglue

#endif
