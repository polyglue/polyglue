#ifndef POLYGLUE_CSHARP_ATTACHMENT_HPP
#define POLYGLUE_CSHARP_ATTACHMENT_HPP

#include <cstdint>
#include <polyglue/host-attachment.hpp>
#include <polyglue/status.hpp>

namespace polyglue::csharp {

// The one attachment of .NET in the process runtime. C# binds its implementations, delegates and observations in it.
class Attachment {
   public:
    static Status scope(abi::Token& output) noexcept {
        return shared().scope(nullptr, output);
    }

    static Status close(std::uint64_t timeoutMilliseconds) noexcept {
        return shared().close(timeoutMilliseconds);
    }

   private:
    // The CLR attaches a native thread by itself, so C# runs on every thread.
    static std::uint8_t POLYGLUE_CALL isCurrent(void*) noexcept {
        return 1;
    }

    static detail::HostAttachment& shared() noexcept {
        static detail::HostAttachment stored(isCurrent);
        return stored;
    }
};

}  // namespace polyglue::csharp

#endif
