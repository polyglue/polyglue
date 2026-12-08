#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-cancellation-private.h>
#include <polyglue/service.h>

@implementation PolyGlueObjcCancellationSource {
    polyglue::abi::Token storedSource;
    PolyGlueObjcCancellationToken *storedToken;
}

- (instancetype)initWithError:(NSError **)error {
    self = [super init];
    if (self == nil) {
        return nil;
    }

    polyglue::abi::Token context{};

    if (!polyglue::ObjcBridge::check(polyglue_runtime_context(&context), error) || !polyglue::ObjcBridge::check(polyglue_cancel_source_create(context, &storedSource), error)) {
        return nil;
    }

    polyglue::abi::Token token{};

    if (!polyglue::ObjcBridge::check(polyglue_cancel_source_token(storedSource, &token), error)) {
        (void)polyglue_cancel_source_release(storedSource);
        storedSource = polyglue::abi::Token{};
        return nil;
    }

    storedToken = [[PolyGlueObjcCancellationToken alloc] initTakingToken:token];
    return self;
}

- (PolyGlueObjcCancellationToken *)token {
    return storedToken;
}

- (void)cancel {
    (void)polyglue_cancel_source_request(storedSource);
}

- (void)dealloc {
    if (storedToken != nil) {
        (void)polyglue_cancel_source_release(storedSource);
    }
}

@end
