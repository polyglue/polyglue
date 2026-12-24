#ifndef POLYGLUE_WASM_HOST_HPP
#define POLYGLUE_WASM_HOST_HPP

#include <cstdint>
#include <polyglue/host-attachment.hpp>

namespace polyglue::wasm {

// The one attachment of JavaScript in the process runtime. JavaScript binds its implementations and observations in it and holds every reference it keeps through it.
class Host {
   public:
    static Status scope(abi::Token& output) noexcept { return attachment().scope(nullptr, output); }

    // Holds a ticket JavaScript keeps, so a call through it fails once JavaScript closes.
    static Status hold(abi::Token ticket) noexcept {
        abi::Token token{};
        const auto status = scope(token);
        return status == Status::Ok ? static_cast<Status>(polyglue_attachment_hold(token, ticket, nullptr)) : status;
    }

    // The instance has one thread, so waiting would keep native code from releasing what it still holds. A pending close answers at once.
    static Status close() noexcept { return attachment().close(0); }

   private:
    // Every call of the instance runs on the one thread of JavaScript.
    static std::uint8_t POLYGLUE_CALL isCurrent(void*) noexcept { return 1; }

    static detail::HostAttachment& attachment() noexcept {
        static detail::HostAttachment stored(isCurrent);
        return stored;
    }
};

}  // namespace polyglue::wasm

#endif
