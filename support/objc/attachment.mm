#include <polyglue/objc/attachment.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>

namespace polyglue::objc {

abi::Token Attachment::token() {
    abi::Token scope{};

    if (const auto status = host().scope(nullptr, scope); status != Status::Ok) {
        throw RuntimeError(status);
    }

    return scope;
}

void Attachment::hold(abi::Token ticket) {
    detail::Runtime::hold(ticket, token());
}

void Attachment::close(std::uint64_t timeoutMilliseconds) {
    if (const auto status = host().close(timeoutMilliseconds); status != Status::Ok) {
        throw RuntimeError(status);
    }
}

detail::HostAttachment &Attachment::host() noexcept {
    static detail::HostAttachment stored(isCurrent);
    return stored;
}

// Native code calls Objective-C on its own thread, so every thread belongs to it.
std::uint8_t POLYGLUE_CALL Attachment::isCurrent(void *) noexcept {
    return 1;
}

}  // namespace polyglue::objc
