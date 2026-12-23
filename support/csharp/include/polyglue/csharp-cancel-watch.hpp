#ifndef POLYGLUE_CSHARP_CANCEL_WATCH_HPP
#define POLYGLUE_CSHARP_CANCEL_WATCH_HPP

#include <cstdint>
#include <polyglue/csharp-host.hpp>

namespace polyglue::csharp {

// Tells a .NET observer once that what it watches was cancelled: a token, an async operation or the reader of a stream. The notification retires once, and .NET frees the observer's handle then.
class CancelWatch {
   public:
    explicit CancelWatch(std::intptr_t key) noexcept : storedKey(key) {}

    static void POLYGLUE_CALL notify(void* data) noexcept {
        Host::ready(static_cast<CancelWatch*>(data)->storedKey);
    }

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        auto* watch = static_cast<CancelWatch*>(data);
        const auto key = watch->storedKey;
        delete watch;
        Host::release(key);
    }

   private:
    std::intptr_t storedKey;
};

}  // namespace polyglue::csharp

#endif
