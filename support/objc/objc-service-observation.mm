#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-host-private.h>
#import <polyglue/objc-provider-private.h>
#import <polyglue/objc-service-observation-private.h>

#include <cstdlib>

// Holds the observer's queue and handler for the runtime, which signals on the thread that changed the service.
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcServiceSignal : NSObject
- (instancetype)initWithQueue:(dispatch_queue_t)queue handler:(void (^)(void))handler;
- (void)deliver;
@end

@implementation PolyGlueObjcServiceSignal {
    dispatch_queue_t storedQueue;
    void (^storedHandler)(void);
}

- (instancetype)initWithQueue:(dispatch_queue_t)queue handler:(void (^)(void))handler {
    self = [super init];

    if (self != nil) {
        storedQueue = queue;
        storedHandler = [handler copy];
    }

    return self;
}

- (void)deliver {
    dispatch_async(storedQueue, storedHandler);
}

+ (void)dispatch:(void *)cookie {
    @autoreleasepool {
        [(__bridge PolyGlueObjcServiceSignal *)cookie deliver];
    }
}

+ (void)destroy:(void *)cookie {
    @autoreleasepool {
        PolyGlueObjcServiceSignal *signal = (__bridge_transfer PolyGlueObjcServiceSignal *)cookie;
        (void)signal;
    }
}
@end

@implementation PolyGlueObjcServiceObservation {
    polyglue::abi::Token storedObservation;
}

- (instancetype)initTakingObservation:(polyglue::abi::Token)observation {
    self = [super init];

    if (self != nil) {
        storedObservation = observation;
    }

    return self;
}

+ (instancetype)observeService:(polyglue::abi::ServiceKey)key queue:(dispatch_queue_t)queue handler:(void (^)(void))handler error:(NSError **)error {
    polyglue::abi::Token context{};

    if (!polyglue::ObjcHost::scope(context, error)) {
        return nil;
    }

    PolyGlueObjcServiceObservation *observation = [self alloc];
    void *cookie = (__bridge_retained void *)[[PolyGlueObjcServiceSignal alloc] initWithQueue:queue handler:handler];
    polyglue::abi::Notification notification{cookie, [](void *data) { [PolyGlueObjcServiceSignal dispatch:data]; }, [](void *data) { [PolyGlueObjcServiceSignal destroy:data]; }};
    polyglue::abi::Token token{};

    if (!polyglue::ObjcBridge::check(polyglue_service_observe(context, key, &notification, &token, nullptr), error)) {
        [PolyGlueObjcServiceSignal destroy:cookie];
        return nil;
    }

    return [observation initTakingObservation:token];
}

- (void)close {
    polyglue::abi::Token observation{};

    @synchronized(self) {
        observation = storedObservation;
        storedObservation = {};
    }

    if (observation.ticket != 0 && polyglue_service_observation_close(observation, nullptr) != polyglue::Status::Ok) {
        std::abort();
    }
}

- (void)dealloc {
    [self close];
}
@end
