#include <memory>
#include <polyglue/objc/failures.hpp>
#include <polyglue/objc/signal.hpp>
#include <polyglue/objc/stream-pump.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <utility>

using polyglue::RuntimeError;
using polyglue::Status;
using polyglue::detail::RuntimeCall;
using polyglue::objc::Failures;
using polyglue::objc::Signal;
using StreamTicket = polyglue::detail::Ticket<nullptr, polyglue_stream_release>;

// clang-format off
@implementation PolyGlueStreamPump {
    PolyGlueStream *storedStream;
    polyglue::objc::StreamItems storedItems;
    StreamTicket storedProducer;
    // The item that waits until the reader asks for it.
    std::shared_ptr<polyglue::abi::Payload> storedItem;
}

+ (polyglue::abi::Token)pump:(PolyGlueStream *)stream items:(polyglue::objc::StreamItems)items {
    polyglue::abi::Token producer{};
    polyglue::abi::Token source{};
    RuntimeCall runtime;
    runtime.require(polyglue_stream_create(polyglue::detail::Runtime::context(), polyglue::abi::streamDefaultCapacity, &producer, &source, runtime.details()));
    StreamTicket reader(source);
    PolyGlueStreamPump *pump = [[self alloc] initWithStream:stream items:items producer:producer];
    // A reader that leaves while the stream waits for its next item stops the stream too.
    Signal::watch(producer, polyglue_stream_producer_cancel_watch, [stream] { [stream cancel]; });
    [pump next];
    return reader.release();
}

- (instancetype)initWithStream:(PolyGlueStream *)stream items:(polyglue::objc::StreamItems)items producer:(polyglue::abi::Token)producer {
    self = [super init];

    if (self != nil) {
        storedStream = stream;
        storedItems = items;
        storedProducer = StreamTicket(producer);
    }

    return self;
}

// Reads the next item only after the stream took the one before, so the pump holds one at most.
- (void)next {
    [storedStream nextWithCompletion:^(id item, NSError *error) {
        if (item == nil) {
            [self finish:error];
            return;
        }

        NSError *failure = nil;

        if (!Failures::run("", &failure, [&] { self->storedItem = [PolyGlueStreamPump own:Failures::result([&] { return self->storedItems.write(item); })]; })) {
            [self->storedStream cancel];
            [self finish:failure];
            return;
        }

        [self offer];
    }];
}

+ (std::shared_ptr<polyglue::abi::Payload>)own:(polyglue::abi::Payload)payload {
    return {new polyglue::abi::Payload(payload), [](polyglue::abi::Payload *item) {
        if (item->data != nullptr) {
            item->destroy(item->data);
        }

        delete item;
    }};
}

- (void)offer {
    const auto status = static_cast<Status>(polyglue_stream_push(storedProducer.token(), storedItem.get(), nullptr));

    if (status == Status::NotReady) {
        NSError *error = nil;

        if (!Failures::run("", &error, [&] { Signal::watch(storedProducer.token(), polyglue_stream_producer_watch, [self] { [self offer]; }); })) {
            [storedStream cancel];
            [self finish:error];
        }

        return;
    }

    storedItem = nullptr;

    // A reader that cancelled stops the stream.
    if (status != Status::Ok) {
        [storedStream cancel];
        [self finish:Failures::error(RuntimeError(status))];
        return;
    }

    [self next];
}

// A reader that cancelled has ended the stream already.
- (void)finish:(NSError *)error {
    if (error == nil) {
        (void)polyglue_stream_end(storedProducer.token(), Status::Ok, nullptr);
    } else {
        polyglue::abi::ErrorDetails *details = nullptr;
        const auto status = polyglue::detail::Failure::publish(&details, Failures::provider(error, ""));
        // Without memory for the details the stream still ends with the status.
        (void)(details == nullptr ? polyglue_stream_end(storedProducer.token(), status, nullptr) : polyglue_stream_fail(storedProducer.token(), details, nullptr));
    }

    storedProducer = StreamTicket();
}

@end
// clang-format on
