#import <polyglue/objc-provider-private.h>

#include <cstdlib>

NSErrorDomain const PolyGlueObjcErrorDomain = @"PolyGlue";

BOOL PolyGlueObjcCheck(polyglue_status status, NSError **error) {
    if (error != nullptr) {
        const char *name = polyglue_status_name(status);
        NSString *description = [NSString stringWithFormat:@"PolyGlue status %s (%u)", name != nullptr ? name : "UNKNOWN_STATUS", status];
        *error = status == POLYGLUE_OK ? nil : [NSError errorWithDomain:PolyGlueObjcErrorDomain code:status userInfo:@{NSLocalizedDescriptionKey : description}];
    }

    return status == POLYGLUE_OK ? YES : NO;
}

polyglue_status PolyGlueObjcProviderFailure(NSError *error) {
    if ([error.domain isEqualToString:PolyGlueObjcErrorDomain] && error.code > POLYGLUE_OK && error.code <= POLYGLUE_PROVIDER_FAILED) {
        return static_cast<polyglue_status>(error.code);
    }

    return POLYGLUE_PROVIDER_FAILED;
}

void POLYGLUE_CALL PolyGlueObjcDestroyProvider(void *cookie) {
    @autoreleasepool {
        id provider = (__bridge_transfer id)cookie;
        (void)provider;
    }
}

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

    if (!PolyGlueObjcCheck(polyglue_provider_retain(owner, &retained), error)) {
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
        return PolyGlueObjcCheck(POLYGLUE_INVALID_ARGUMENT, error);
    }

    polyglue_token current{};
    const auto status = [self readOwner:&current];
    return PolyGlueObjcCheck(status == POLYGLUE_OK ? polyglue_provider_retain(current, owner) : status, error);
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
    return PolyGlueObjcCheck([self releaseOwner], error);
}

- (void)dealloc {
    const auto status = [self releaseOwner];

    if (status != POLYGLUE_OK) {
        std::abort();
    }
}
@end
