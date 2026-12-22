#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-host-private.h>
#import <polyglue/objc-host.h>

namespace polyglue {

bool ObjcHost::scope(abi::Token &output, NSError **error) {
    return ObjcBridge::check(attachment().scope(nullptr, output), error);
}

detail::HostAttachment &ObjcHost::attachment() noexcept {
    static detail::HostAttachment stored(isCurrent);
    return stored;
}

// Native code calls Objective-C on its own thread, so every thread belongs to it.
std::uint8_t POLYGLUE_CALL ObjcHost::isCurrent(void *) noexcept {
    return 1;
}

}  // namespace polyglue

@implementation PolyGlueObjcHost

+ (BOOL)closeWithTimeoutMilliseconds:(uint64_t)timeoutMilliseconds error:(NSError **)error {
    return polyglue::ObjcBridge::check(polyglue::ObjcHost::attachment().close(timeoutMilliseconds), error);
}

@end
