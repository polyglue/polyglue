#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-provider-private.h>
#import <polyglue/objc-weak-ref-private.h>

// Every generated proxy and call-only class opens a provider owner through this initializer.
@protocol PolyGlueObjcReopened <NSObject>
- (instancetype)initWithPolyglueOwner:(PolyGlueObjcProvider *)owner;
@end

@implementation PolyGlueObjcWeakRef {
    polyglue::abi::Token storedToken;
    polyglue::ObjcWeakOpen storedOpen;
}

- (instancetype)initTakingWeak:(polyglue::abi::Token)weak open:(polyglue::ObjcWeakOpen)open {
    self = [super init];
    if (self != nil) {
        storedToken = weak;
        storedOpen = open;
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
        PolyGlueObjcProvider *provider = [[PolyGlueObjcProvider alloc] initTakingOwner:live];
        return [(id<PolyGlueObjcReopened>)[reopened alloc] initWithPolyglueOwner:provider];
    };
    // clang-format on
    return [self initTakingWeak:weak open:open];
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
    if (!polyglue_provider_is_empty(storedToken)) {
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
