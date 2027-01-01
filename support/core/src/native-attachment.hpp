#ifndef POLYGLUE_NATIVE_ATTACHMENT_HPP
#define POLYGLUE_NATIVE_ATTACHMENT_HPP

#include <cstddef>
#include <cstdint>
#include <new>
#include <polyglue/host-attachment.hpp>

namespace polyglue {

// The C and C++ code of one app shares one attachment, because it has no host runtime of its own. Like the runtime, it is never destroyed, and it needs no allocation.
class NativeAttachment {
   public:
    static detail::HostAttachment& instance() {
        alignas(detail::HostAttachment) static std::byte storage[sizeof(detail::HostAttachment)];
        static auto* const attachment = new (storage) detail::HostAttachment(anyThread);
        return *attachment;
    }

   private:
    static std::uint8_t POLYGLUE_CALL anyThread(void*) noexcept {
        return 1;
    }
};

}  // namespace polyglue

#endif
