#import <polyglue/objc-cancellation-private.h>

@implementation PolyGlueObjcCancellationToken {
    polyglue_token storedToken;
}

- (instancetype)initTakingToken:(polyglue_token)token {
    self = [super init];
    if (self != nil) {
        storedToken = token;
    }

    return self;
}

- (polyglue_token)token {
    return storedToken;
}

- (BOOL)isCancelled {
    uint8_t requested = 0;
    const auto status = polyglue_cancel_token_requested(storedToken, &requested);
    return status != POLYGLUE_OK || requested != 0 ? YES : NO;
}

- (void)dealloc {
    (void)polyglue_cancel_token_release(storedToken);
}

@end

namespace polyglue {

PolyGlueObjcCancellationToken *ObjcCancellation::retain(polyglue_token token) {
    polyglue_token retained{};

    if (polyglue_cancel_token_retain(token, &retained) != POLYGLUE_OK) {
        return nil;
    }

    return [[PolyGlueObjcCancellationToken alloc] initTakingToken:retained];
}

}  // namespace polyglue
