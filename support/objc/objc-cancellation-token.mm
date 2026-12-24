#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-cancellation-private.h>

@implementation PolyGlueObjcCancellationToken {
    polyglue::abi::Token storedToken;
}

- (instancetype)initTakingToken:(polyglue::abi::Token)token {
    self = [super init];
    if (self != nil) {
        storedToken = token;
    }

    return self;
}

- (polyglue::abi::Token)token {
    return storedToken;
}

- (BOOL)isCancelled {
    uint8_t requested = 0;
    const auto status = polyglue_cancel_token_requested(storedToken, &requested, nullptr);
    return status != polyglue::Status::Ok || requested != 0 ? YES : NO;
}

- (void)dealloc {
    (void)polyglue_cancel_token_release(storedToken, nullptr);
}

@end

namespace polyglue {

PolyGlueObjcCancellationToken *ObjcCancellation::retain(abi::Token token) {
    abi::Token retained{};
    ObjcBridge::require(polyglue_cancel_token_retain(token, &retained, nullptr));
    return [[PolyGlueObjcCancellationToken alloc] initTakingToken:retained];
}

}  // namespace polyglue
