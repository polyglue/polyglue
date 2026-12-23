#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-stream-pump-private.h>
#include <polyglue/service.h>

// One step runs at a time: the next read starts only after the previous item was offered, so the pump holds at most one item.
@implementation PolyGlueObjcStreamPump {
    PolyGlueObjcStream *storedStream;
    polyglue::ObjcStreamOffer storedOffer;
    polyglue::abi::Token storedProducer;
    id storedItem;
}

+ (polyglue::Status)pump:(PolyGlueObjcStream *)stream offer:(polyglue::ObjcStreamOffer)offer source:(polyglue::abi::Token *)source {
    polyglue::abi::Token context{};
    polyglue::abi::Token producer{};
    auto status = static_cast<polyglue::Status>(polyglue_runtime_context(&context, nullptr));

    if (status == polyglue::Status::Ok) {
        status = static_cast<polyglue::Status>(polyglue_stream_create(context, polyglue::abi::streamDefaultCapacity, &producer, source, nullptr));
    }

    if (status != polyglue::Status::Ok) {
        return status;
    }

    PolyGlueObjcStreamPump *pump = [[self alloc] initWithStream:stream offer:offer producer:producer];

    // A reader that leaves while the Objective-C stream waits for its next item stops that stream as well. The runtime keeps the pump until the stream ends.
    void *cookie = (__bridge_retained void *)pump;
    polyglue::abi::Notification stopped{cookie, [](void *data) { [PolyGlueObjcStreamPump stop:data]; }, [](void *data) { [PolyGlueObjcStreamPump destroy:data]; }};
    status = static_cast<polyglue::Status>(polyglue_stream_producer_cancel_watch(producer, &stopped, nullptr));

    if (status != polyglue::Status::Ok) {
        [self destroy:cookie];
        [pump end:status];
        polyglue_stream_clear(source);
        return status;
    }

    [pump next];
    return polyglue::Status::Ok;
}

- (instancetype)initWithStream:(PolyGlueObjcStream *)stream offer:(polyglue::ObjcStreamOffer)offer producer:(polyglue::abi::Token)producer {
    self = [super init];

    if (self != nil) {
        storedStream = stream;
        storedOffer = offer;
        storedProducer = producer;
    }

    return self;
}

// Reads the next item. The completion block keeps the pump alive until the item arrives.
- (void)next {
    [storedStream nextWithCompletion:^(id _Nullable item, NSError *_Nullable error) {
      if (item == nil) {
          [self finish:error];
          return;
      }

      self->storedItem = item;
      [self offer];
    }];
}

// Offers the held item, or waits for the reader's demand when the stream has no room for it yet.
- (void)offer {
    const auto status = storedOffer(storedProducer, storedItem);

    if (status == polyglue::Status::NotReady) {
        void *cookie = (__bridge_retained void *)self;
        polyglue::abi::Notification notification{cookie, [](void *data) { [PolyGlueObjcStreamPump signal:data]; }, [](void *data) { [PolyGlueObjcStreamPump destroy:data]; }};
        const auto watched = static_cast<polyglue::Status>(polyglue_stream_producer_watch(storedProducer, &notification, nullptr));

        if (watched != polyglue::Status::Ok) {
            [PolyGlueObjcStreamPump destroy:cookie];
            [storedStream cancel];
            [self end:watched];
        }

        return;
    }

    storedItem = nil;

    // A reader that cancelled, or an item the stream refused, stops the Objective-C stream as well.
    if (status != polyglue::Status::Ok) {
        [storedStream cancel];
        [self end:status];
        return;
    }

    [self next];
}

// A failed Objective-C stream passes the description of its NSError to the reader. Without memory for it the stream still ends with the status.
- (void)finish:(NSError *_Nullable)error {
    const auto status = error == nil ? polyglue::Status::Ok : polyglue::ObjcBridge::providerFailure(error);
    polyglue::abi::ErrorDetails *details = nullptr;

    if (status != polyglue::Status::Ok && status != polyglue::Status::Cancelled) {
        (void)polyglue::ObjcBridge::providerFailure(error, &details, "");
    }

    if (details == nullptr) {
        [self end:status];
        return;
    }

    (void)polyglue_stream_fail(storedProducer, details, nullptr);
    (void)polyglue_stream_release(storedProducer, nullptr);
    storedProducer = {};
}

// A reader that cancelled has already ended the stream, so only the producer's own outcome is reported.
- (void)end:(polyglue::Status)status {
    (void)polyglue_stream_end(storedProducer, status, nullptr);
    (void)polyglue_stream_release(storedProducer, nullptr);
    storedProducer = {};
}

// The runtime signals on the thread that made room, so the offer continues on a global queue.
+ (void)signal:(void *)cookie {
    @autoreleasepool {
        PolyGlueObjcStreamPump *pump = (__bridge PolyGlueObjcStreamPump *)cookie;

        dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
          [pump offer];
        });
    }
}

+ (void)stop:(void *)cookie {
    @autoreleasepool {
        PolyGlueObjcStreamPump *pump = (__bridge PolyGlueObjcStreamPump *)cookie;
        PolyGlueObjcStream *stream = pump->storedStream;

        dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
          [stream cancel];
        });
    }
}

+ (void)destroy:(void *)cookie {
    @autoreleasepool {
        PolyGlueObjcStreamPump *pump = (__bridge_transfer PolyGlueObjcStreamPump *)cookie;
        (void)pump;
    }
}

@end
