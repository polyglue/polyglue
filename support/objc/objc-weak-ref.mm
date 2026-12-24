#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-host-private.h>
#import <polyglue/objc-provider-private.h>
#import <polyglue/objc-weak-ref-private.h>

// Every generated proxy and call-only class opens a provider owner through this initializer.
@protocol PolyGlueObjcReopened <NSObject>
- (instancetype)initWithPolyglueOwner:(PolyGlueObjcProvider *)owner;
@end

@implementation PolyGlueObjcWeakRef {
    polyglue::abi::Token storedToken;
    polyglue::ObjcWeakOpen storedOpen;
    polyglue::Status storedStatus;
}

- (instancetype)initTakingWeak:(polyglue::abi::Token)weak open:(polyglue::ObjcWeakOpen)open {
    self = [super init];
    if (self != nil) {
        storedToken = weak;
        storedOpen = open;
        storedStatus = polyglue_provider_is_empty(weak) ? polyglue::Status::Ok : polyglue::ObjcHost::hold(weak);

        // A ticket that Objective-C cannot hold is released here, so native code refuses it as stale and locking it reports why.
        if (storedStatus != polyglue::Status::Ok) {
            (void)polyglue_weak_release(weak, nullptr);
        }
    }

    return self;
}

// Only a reference that crosses as a provider can be weakened, and locking it opens an object of the same class.
- (instancetype)initWeakening:(id)value error:(NSError **)error {
    if (![value conformsToProtocol:@protocol(PolyGlueObjcOwned)] || ![[value class] instancesRespondToSelector:@selector(initWithPolyglueOwner:)]) {
        polyglue::ObjcBridge::check(polyglue::Status::InvalidArgument, error);
        return nil;
    }

    polyglue::abi::Token owner{};

    if (!polyglue::ObjcBridge::check([((id<PolyGlueObjcOwned>)value).polyglueOwner readOwner:&owner], error)) {
        return nil;
    }

    polyglue::abi::Token weak{};

    if (!polyglue::ObjcBridge::check(polyglue_provider_weaken(owner, &weak, nullptr), error)) {
        return nil;
    }

    Class reopened = [value class];
    // clang-format off
    polyglue::ObjcWeakOpen open = ^id _Nullable(polyglue::abi::Token live) {
        PolyGlueObjcProvider *provider = [[PolyGlueObjcProvider alloc] initHoldingOwner:live];
        return [(id<PolyGlueObjcReopened>)[reopened alloc] initWithPolyglueOwner:provider];
    };
    // clang-format on
    self = [self initTakingWeak:weak open:open];

    if (self == nil || !polyglue::ObjcBridge::check(storedStatus, error)) {
        return nil;
    }

    return self;
}

- (polyglue::abi::Token)token {
    return storedToken;
}

- (BOOL)isEmpty {
    return polyglue_provider_is_empty(storedToken) ? YES : NO;
}

- (id)lockWithError:(NSError **)error {
    if (polyglue_provider_is_empty(storedToken)) {
        return nil;
    }

    if (!polyglue::ObjcBridge::check(storedStatus, error)) {
        return nil;
    }

    polyglue::abi::Token owner{};
    uint32_t present = 0;

    if (!polyglue::ObjcBridge::check(polyglue_weak_upgrade(storedToken, &owner, &present, nullptr), error)) {
        return nil;
    }

    if (present == 0) {
        return nil;
    }

    return storedOpen(owner);
}

- (void)dealloc {
    if (!polyglue_provider_is_empty(storedToken) && storedStatus == polyglue::Status::Ok) {
        (void)polyglue_weak_release(storedToken, nullptr);
    }
}

@end

namespace polyglue {

PolyGlueObjcWeakRef *ObjcWeak::retain(abi::Token weak, ObjcWeakOpen open) {
    if (polyglue_provider_is_empty(weak)) {
        return [[PolyGlueObjcWeakRef alloc] initTakingWeak:weak open:open];
    }

    abi::Token retained{};

    if (polyglue_weak_retain(weak, &retained, nullptr) != Status::Ok) {
        return nil;
    }

    return [[PolyGlueObjcWeakRef alloc] initTakingWeak:retained open:open];
}

PolyGlueObjcWeakRef *ObjcWeak::adopt(abi::Token weak, ObjcWeakOpen open) {
    return [[PolyGlueObjcWeakRef alloc] initTakingWeak:weak open:open];
}

}  // namespace polyglue
