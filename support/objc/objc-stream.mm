#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-host-private.h>
#import <polyglue/objc-stream-delivery-private.h>
#import <polyglue/objc-stream-private.h>

@implementation PolyGlueObjcStream {
    polyglue::abi::Token storedSource;
    polyglue::abi::Token storedSubscription;
    polyglue::ObjcStreamTake storedTake;
    polyglue::Status storedStatus;
    void (^storedProducer)(void (^)(id _Nullable, NSError *_Nullable));
    void (^storedPending)(id _Nullable, NSError *_Nullable);
    BOOL storedRequested;
    BOOL storedFinished;
    BOOL storedCancelled;
}

- (instancetype)initTakingSource:(polyglue::abi::Token)source take:(polyglue::ObjcStreamTake)take {
    self = [super init];

    if (self != nil) {
        storedSource = source;
        storedTake = take;
        storedStatus = polyglue::ObjcHost::hold(source);
    }

    return self;
}

+ (instancetype)streamWithProducer:(void (^)(void (^)(id _Nullable, NSError *_Nullable)))producer {
    return [[self alloc] initWithProducer:producer];
}

- (instancetype)initWithProducer:(void (^)(void (^)(id _Nullable, NSError *_Nullable)))producer {
    self = [super init];

    if (self != nil) {
        storedProducer = [producer copy];
    }

    return self;
}

- (void)nextWithCompletion:(void (^)(id _Nullable, NSError *_Nullable))completion {
    if (storedProducer != nil) {
        [self produceWithCompletion:completion];
        return;
    }

    auto status = polyglue::Status::Ok;
    BOOL ended = NO;

    @synchronized(self) {
        if (storedCancelled) {
            status = polyglue::Status::Cancelled;
        } else if (storedFinished) {
            ended = YES;
        } else if (storedPending != nil) {
            status = polyglue::Status::InvalidState;
        } else {
            status = [self subscribe];

            if (status == polyglue::Status::Ok && !storedRequested) {
                status = static_cast<polyglue::Status>(polyglue_stream_request(storedSubscription, 1, nullptr));
                storedRequested = status == polyglue::Status::Ok;
            }

            if (status == polyglue::Status::Ok) {
                storedPending = [completion copy];
            } else {
                storedFinished = YES;
            }
        }
    }

    if (ended || status != polyglue::Status::Ok) {
        [PolyGlueObjcStream deliver:completion item:nil status:status details:nullptr];
        return;
    }

    [self poll];
}

- (void)cancel {
    polyglue::abi::Token subscription{};
    void (^pending)(id _Nullable, NSError *_Nullable) = nil;

    @synchronized(self) {
        if (storedCancelled || storedFinished) {
            return;
        }

        storedCancelled = YES;
        pending = storedPending;
        storedPending = nil;

        if ([self subscribe] == polyglue::Status::Ok) {
            subscription = storedSubscription;
        }
    }

    // Cancelling the subscription tells the producer to stop and drops the runtime's wakeup, so the waiting read is answered here.
    if (!polyglue_provider_is_empty(subscription)) {
        (void)polyglue_stream_cancel(subscription, nullptr);
    }

    if (pending != nil) {
        [PolyGlueObjcStream deliver:pending item:nil status:polyglue::Status::Cancelled details:nullptr];
    }
}

// Runs the producer once for the waiting read. The stream stays alive until the producer delivers or releases its deliver block, and a delivery after a cancellation finds no waiting read.
- (void)produceWithCompletion:(void (^)(id _Nullable, NSError *_Nullable))completion {
    auto status = polyglue::Status::Ok;
    BOOL ended = NO;

    @synchronized(self) {
        if (storedCancelled) {
            status = polyglue::Status::Cancelled;
        } else if (storedFinished) {
            ended = YES;
        } else if (storedPending != nil) {
            status = polyglue::Status::InvalidState;
        } else {
            storedPending = [completion copy];
        }
    }

    if (ended || status != polyglue::Status::Ok) {
        [PolyGlueObjcStream deliver:completion item:nil status:status details:nullptr];
        return;
    }

    PolyGlueObjcStreamDelivery *delivery = [[PolyGlueObjcStreamDelivery alloc] initWithReceiver:^(id _Nullable item, NSError *_Nullable error) {
      [self produced:item error:error];
    }];
    storedProducer(^(id _Nullable item, NSError *_Nullable error) {
      [delivery deliver:item error:error];
    });
}

- (void)produced:(id _Nullable)item error:(NSError *_Nullable)error {
    void (^completion)(id _Nullable, NSError *_Nullable) = nil;

    @synchronized(self) {
        completion = storedPending;
        storedPending = nil;

        if (completion != nil && item == nil) {
            storedFinished = YES;
        }
    }

    if (completion == nil) {
        return;
    }

    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      completion(item, item == nil ? error : nil);
    });
}

// Moves the source into a subscription the first time the stream is read or cancelled. The caller holds the lock.
- (polyglue::Status)subscribe {
    if (!polyglue_provider_is_empty(storedSubscription)) {
        return polyglue::Status::Ok;
    }

    if (polyglue_provider_is_empty(storedSource)) {
        return polyglue::Status::InvalidState;
    }

    auto status = storedStatus;

    if (status == polyglue::Status::Ok) {
        status = static_cast<polyglue::Status>(polyglue_stream_subscribe(storedSource, &storedSubscription, nullptr));
    }

    polyglue_stream_clear(&storedSource);

    if (status == polyglue::Status::Ok) {
        status = polyglue::ObjcHost::hold(storedSubscription);
    }

    if (status != polyglue::Status::Ok) {
        polyglue_stream_clear(&storedSubscription);
    }

    return status;
}

// Takes the next event for the waiting read, or waits for the runtime to signal that one is ready.
- (void)poll {
    void (^completion)(id _Nullable, NSError *_Nullable) = nil;
    id item = nil;
    auto status = polyglue::Status::Ok;
    polyglue::abi::ErrorDetails *details = nullptr;

    @synchronized(self) {
        if (storedPending == nil) {
            return;
        }

        if (!storedTake(storedSubscription, &item, &status, &details)) {
            void *cookie = (__bridge_retained void *)self;
            polyglue::abi::Notification notification{cookie, [](void *data) { [PolyGlueObjcStream signal:data]; }, [](void *data) { [PolyGlueObjcStream destroy:data]; }};
            status = static_cast<polyglue::Status>(polyglue_stream_watch(storedSubscription, &notification, nullptr));

            if (status == polyglue::Status::Ok) {
                return;
            }

            [PolyGlueObjcStream destroy:cookie];
        }

        completion = storedPending;
        storedPending = nil;
        storedRequested = NO;
        storedFinished = item == nil;
    }

    [PolyGlueObjcStream deliver:completion item:item status:status details:details];
}

// A failed end carries the details its producer published into the NSError, which releases them.
+ (void)deliver:(void (^)(id _Nullable, NSError *_Nullable))completion item:(id _Nullable)item status:(polyglue::Status)status details:(polyglue::abi::ErrorDetails *_Nullable)details {
    NSError *error = nil;
    polyglue::ObjcBridge::check(static_cast<polyglue::abi::Status>(status), details, &error);

    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
      completion(item, error);
    });
}

// The runtime signals on the thread that made the stream ready, so the read continues on a global queue.
+ (void)signal:(void *)cookie {
    @autoreleasepool {
        PolyGlueObjcStream *stream = (__bridge PolyGlueObjcStream *)cookie;

        dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
          [stream poll];
        });
    }
}

+ (void)destroy:(void *)cookie {
    @autoreleasepool {
        PolyGlueObjcStream *stream = (__bridge_transfer PolyGlueObjcStream *)cookie;
        (void)stream;
    }
}

- (void)dealloc {
    polyglue_stream_clear(&storedSubscription);
    polyglue_stream_clear(&storedSource);
}
@end
