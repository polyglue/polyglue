#include <memory>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/objc/attachment.hpp>
#include <polyglue/objc/failures.hpp>
#include <polyglue/objc/signal.hpp>
#include <polyglue/objc/stream-delivery.hpp>
#include <polyglue/objc/stream-source.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/runtime-call.hpp>
#include <utility>

using polyglue::RuntimeError;
using polyglue::Status;
using polyglue::detail::RuntimeCall;
using polyglue::objc::Failures;
using StreamTicket = polyglue::detail::Ticket<nullptr, polyglue_stream_release>;

typedef void (^PolyGlueStreamCompletion)(id item, NSError *error);

// clang-format off
@implementation PolyGlueStream {
    // A stream that another language or C++ produces.
    StreamTicket storedSource;
    StreamTicket storedSubscription;
    polyglue::objc::StreamItems storedItems;
    BOOL storedRequested;
    // A stream that Objective-C produces.
    void (^storedProducer)(PolyGlueStreamCompletion);
    PolyGlueStreamCompletion storedPending;
    BOOL storedFinished;
    BOOL storedCancelled;
}

+ (instancetype)streamWithProducer:(void (^)(PolyGlueStreamCompletion))producer {
    PolyGlueStream *stream = [[self alloc] initWithSource:{} items:{}];
    stream->storedProducer = [producer copy];
    return stream;
}

- (instancetype)initWithSource:(polyglue::abi::Token)source items:(polyglue::objc::StreamItems)items {
    self = [super init];

    if (self != nil) {
        storedSource = StreamTicket(source);
        storedItems = items;
    }

    return self;
}

- (polyglue::abi::Token)source {
    return storedSource.token();
}

- (void)nextWithCompletion:(PolyGlueStreamCompletion)completion {
    NSError *error = nil;
    BOOL waits = NO;

    @synchronized(self) {
        if (storedCancelled) {
            error = Failures::error(RuntimeError(Status::Cancelled));
        } else if (storedPending != nil) {
            error = Failures::error(RuntimeError(Status::InvalidState));
        } else if (!storedFinished) {
            waits = storedProducer != nil || Failures::run("", &error, [&] { [self request]; });
            storedPending = waits ? [completion copy] : nil;
            storedFinished = !waits;
        }
    }

    if (!waits) {
        [PolyGlueStream deliver:completion item:nil error:error];
    } else if (storedProducer != nil) {
        [self produce];
    } else {
        [self poll];
    }
}

- (void)cancel {
    PolyGlueStreamCompletion pending = nil;

    @synchronized(self) {
        if (storedCancelled || storedFinished) {
            return;
        }

        storedCancelled = YES;
        pending = storedPending;
        storedPending = nil;

        // Cancelling tells the producer to stop and drops the signal of the runtime, so the waiting read is answered here.
        if (storedProducer == nil && Failures::run("", nullptr, [&] { [self subscribe]; })) {
            (void)polyglue_stream_cancel(storedSubscription.token(), nullptr);
        }
    }

    if (pending != nil) {
        [PolyGlueStream deliver:pending item:nil error:Failures::error(RuntimeError(Status::Cancelled))];
    }
}

// Runs the producer once for the waiting read. An answer after a cancellation finds no waiting read.
- (void)produce {
    PolyGlueStreamDelivery *delivery = [[PolyGlueStreamDelivery alloc] initWithReceiver:^(id item, NSError *error) { [self answer:item error:error]; }];
    storedProducer(^(id item, NSError *error) { [delivery deliver:item error:error]; });
}

- (void)answer:(id)item error:(NSError *)error {
    PolyGlueStreamCompletion completion = nil;

    @synchronized(self) {
        completion = storedPending;
        storedPending = nil;
        storedFinished = storedFinished || (completion != nil && item == nil);
    }

    if (completion != nil) {
        [PolyGlueStream deliver:completion item:item error:item == nil ? error : nil];
    }
}

// A stream has one reader, which the first read or a cancellation makes.
- (void)subscribe {
    if (storedSubscription) {
        return;
    }

    const StreamTicket source(storedSource.release());
    polyglue::abi::Token subscription{};
    RuntimeCall runtime;
    runtime.require(polyglue_stream_subscribe(source.token(), &subscription, runtime.details()));
    storedSubscription = StreamTicket(subscription);
    polyglue::objc::Attachment::hold(subscription);
}

- (void)request {
    [self subscribe];

    if (!storedRequested) {
        RuntimeCall runtime;
        runtime.require(polyglue_stream_request(storedSubscription.token(), 1, runtime.details()));
        storedRequested = YES;
    }
}

// Takes the next item for the waiting read, or waits until the runtime has one.
- (void)poll {
    id item = nil;
    NSError *error = nil;
    BOOL waits = NO;

    @synchronized(self) {
        if (storedPending == nil) {
            return;
        }

        const auto succeeded = Failures::run("", &error, [&] {
            polyglue::abi::StreamEvent event{};
            RuntimeCall runtime;
            const auto status = polyglue_stream_pull(storedSubscription.token(), &event, runtime.details());

            if (status == Status::NotReady) {
                polyglue::objc::Signal::watch(storedSubscription.token(), polyglue_stream_watch, [self] { [self poll]; });
                waits = YES;
                return;
            }

            runtime.require(status);
            // The event owns its item or its failure until it leaves this scope.
            const std::unique_ptr<void, polyglue::abi::Destroy> owned(event.item.data, event.item.destroy);

            if (event.kind == polyglue::abi::streamItem) {
                item = storedItems.read(event.item.data);
            } else if (event.status != Status::Ok) {
                polyglue::abi::ErrorDetails *details = nullptr;
                polyglue_error_details_copy(static_cast<const polyglue::abi::ErrorDetails *>(event.item.data), &details);
                throw RuntimeError(static_cast<Status>(event.status), polyglue::detail::ErrorDetailsAbi::adopt(details));
            }
        });

        if (succeeded && waits) {
            return;
        }

        storedRequested = NO;
    }

    [self answer:item error:error];
}

+ (void)deliver:(PolyGlueStreamCompletion)completion item:(id)item error:(NSError *)error {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{ completion(item, error); });
}

@end
// clang-format on
