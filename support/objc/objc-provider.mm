#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-host-private.h>
#import <polyglue/objc-provider-private.h>

#include <cstdlib>

@implementation PolyGlueObjcProvider {
    polyglue::abi::Token storedOwner;
    polyglue::Status storedStatus;
}

- (instancetype)initTakingOwner:(polyglue::abi::Token)owner {
    self = [super init];
    if (self != nil) {
        storedOwner = owner;
        storedStatus = polyglue::Status::StaleHandle;
    }

    return self;
}

// A reference that Objective-C cannot hold is released here, and every call through it reports why.
- (instancetype)initHoldingOwner:(polyglue::abi::Token)owner {
    self = [self initTakingOwner:owner];
    if (self != nil) {
        const auto status = polyglue::ObjcHost::hold(owner);

        if (status != polyglue::Status::Ok) {
            [self releaseOwner];
            storedStatus = status;
        }
    }

    return self;
}

- (polyglue::Status)readOwner:(polyglue::abi::Token *)owner {
    @synchronized(self) {
        *owner = storedOwner;
    }

    return owner->ticket == 0 ? storedStatus : polyglue::Status::Ok;
}

- (polyglue::Status)releaseOwner {
    polyglue::abi::Token owner{};
    @synchronized(self) {
        owner = storedOwner;
        storedOwner = {};
    }

    return owner.ticket == 0 ? polyglue::Status::Ok : static_cast<polyglue::Status>(polyglue_provider_release(owner, nullptr));
}

- (void)dealloc {
    const auto status = [self releaseOwner];

    if (status != polyglue::Status::Ok) {
        std::abort();
    }
}
@end
