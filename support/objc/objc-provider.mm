#import <polyglue/objc-provider-private.h>

#include <cstdlib>

NSErrorDomain const PGObjcErrorDomain = @"PolyGlue";

BOOL PGObjcCheck(pg_status status, NSError **error) {
    if (error != nullptr) {
        const char *name = pg_status_name(status);
        NSString *description = [NSString stringWithFormat:@"PolyGlue status %s (%u)", name != nullptr ? name : "UNKNOWN_STATUS", status];
        *error = status == PG_OK ? nil : [NSError errorWithDomain:PGObjcErrorDomain code:status userInfo:@{NSLocalizedDescriptionKey : description}];
    }

    return status == PG_OK ? YES : NO;
}

pg_status PGObjcProviderFailure(NSError *error) {
    if ([error.domain isEqualToString:PGObjcErrorDomain] && error.code > PG_OK && error.code <= PG_PROVIDER_FAILED) {
        return static_cast<pg_status>(error.code);
    }

    return PG_PROVIDER_FAILED;
}

void PG_CALL PGObjcDestroyProvider(void *cookie) {
    @autoreleasepool {
        id provider = (__bridge_transfer id)cookie;
        (void)provider;
    }
}

@implementation PGObjcProvider {
    pg_token _owner;
}

- (instancetype)initTakingOwner:(pg_token)owner {
    self = [super init];
    if (self != nil) {
        _owner = owner;
    }

    return self;
}

+ (instancetype)retainingNativeOwner:(pg_token)owner error:(NSError **)error {
    PGObjcProvider *provider = [self alloc];
    pg_token retained{};

    if (!PGObjcCheck(pg_provider_retain(owner, &retained), error)) {
        return nil;
    }

    return [provider initTakingOwner:retained];
}

- (pg_status)readOwner:(pg_token *)owner {
    @synchronized(self) {
        *owner = _owner;
    }

    return owner->ticket == 0 ? PG_STALE_HANDLE : PG_OK;
}

- (BOOL)retainNativeOwner:(pg_token *)owner error:(NSError **)error {
    if (owner == nullptr) {
        return PGObjcCheck(PG_INVALID_ARGUMENT, error);
    }

    pg_token current{};
    const auto status = [self readOwner:&current];
    return PGObjcCheck(status == PG_OK ? pg_provider_retain(current, owner) : status, error);
}

- (pg_status)releaseOwner {
    pg_token owner{};
    @synchronized(self) {
        owner = _owner;
        _owner = {};
    }

    return owner.ticket == 0 ? PG_OK : pg_provider_release(owner);
}

- (BOOL)closeWithError:(NSError **)error {
    return PGObjcCheck([self releaseOwner], error);
}

- (void)dealloc {
    const auto status = [self releaseOwner];

    if (status != PG_OK) {
        std::abort();
    }
}
@end
