#pragma once

#include <polyglue/abi.h>

#include <cstdint>
#include <polyglue/host-attachment.hpp>

namespace polyglue::objc {

// The attachment of the Objective-C code of the app. The first use opens it.
class Attachment {
   public:
    Attachment() = delete;

    static abi::Token token();

    // Ties a ticket that Objective-C keeps to the attachment, so a call through it fails once Objective-C closes.
    static void hold(abi::Token ticket);
    static void close(std::uint64_t timeoutMilliseconds);

   private:
    static detail::HostAttachment& host() noexcept;
    static std::uint8_t POLYGLUE_CALL isCurrent(void*) noexcept;
};

}  // namespace polyglue::objc
