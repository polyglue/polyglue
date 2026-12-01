#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-provider-private.h>

#include <cstdlib>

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

- (polyglue_status)readOwner:(polyglue_token *)owner {
    @synchronized(self) {
        *owner = storedOwner;
    }

    return owner->ticket == 0 ? POLYGLUE_STALE_HANDLE : POLYGLUE_OK;
}

- (polyglue_status)releaseOwner {
    polyglue_token owner{};
    @synchronized(self) {
        owner = storedOwner;
        storedOwner = {};
    }

    return owner.ticket == 0 ? POLYGLUE_OK : polyglue_provider_release(owner);
}

- (void)dealloc {
    const auto status = [self releaseOwner];

    if (status != POLYGLUE_OK) {
        std::abort();
    }
}
@end
