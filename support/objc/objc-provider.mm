#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-provider-private.h>

#include <cstdlib>

NSErrorDomain const PolyGlueObjcErrorDomain = @"PolyGlue";

@implementation PolyGlueObjcProvider {
    polyglue_token storedOwner;
}

- (instancetype)initTakingOwner:(polyglue_token)owner {
    self = [super init];
    if (self != nil) {
        storedOwner = owner;
    }

    return self;
}

+ (instancetype)retainingNativeOwner:(polyglue_token)owner error:(NSError **)error {
    PolyGlueObjcProvider *provider = [self alloc];
    polyglue_token retained{};

    if (!polyglue::ObjcBridge::check(polyglue_provider_retain(owner, &retained), error)) {
        return nil;
    }

    return [provider initTakingOwner:retained];
}

- (polyglue_status)readOwner:(polyglue_token *)owner {
    @synchronized(self) {
        *owner = storedOwner;
    }

    return owner->ticket == 0 ? POLYGLUE_STALE_HANDLE : POLYGLUE_OK;
}

- (BOOL)retainNativeOwner:(polyglue_token *)owner error:(NSError **)error {
    if (owner == nullptr) {
        return polyglue::ObjcBridge::check(POLYGLUE_INVALID_ARGUMENT, error);
    }

    polyglue_token current{};
    const auto status = [self readOwner:&current];
    return polyglue::ObjcBridge::check(status == POLYGLUE_OK ? polyglue_provider_retain(current, owner) : status, error);
}

- (polyglue_status)releaseOwner {
    polyglue_token owner{};
    @synchronized(self) {
        owner = storedOwner;
        storedOwner = {};
    }

    return owner.ticket == 0 ? POLYGLUE_OK : polyglue_provider_release(owner);
}

- (BOOL)closeWithError:(NSError **)error {
    return polyglue::ObjcBridge::check([self releaseOwner], error);
}

- (void)dealloc {
    const auto status = [self releaseOwner];

    if (status != POLYGLUE_OK) {
        std::abort();
    }
}
@end
