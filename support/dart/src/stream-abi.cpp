#include <polyglue/stream.h>
#include <polyglue/wire.h>

#include <cstdint>
#include <polyglue/dart/entry.hpp>
#include <polyglue/dart/stream-producer.hpp>
#include <polyglue/dart/watch.hpp>

// A stream resumes its other end on this thread, which may call Dart, so each function that does opens an Entry.
namespace abi = polyglue::abi;
namespace dart = polyglue::dart;
using polyglue::Status;

extern "C" {

POLYGLUE_WIRE_API abi::Status polyglue_dart_stream_subscribe(dart::Attachment* attachment, abi::Token source, abi::Token* subscription) {
    const dart::Entry entry(attachment);
    return polyglue_stream_subscribe(source, subscription, nullptr);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_stream_request(dart::Attachment* attachment, abi::Token subscription, std::uint64_t count) {
    const dart::Entry entry(attachment);
    return polyglue_stream_request(subscription, count, nullptr);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_stream_watch(dart::Attachment* attachment, abi::Token subscription, std::uint32_t key) {
    return dart::Watch::arm(*attachment, subscription, key, polyglue_stream_watch);
}

// Writes the next item as the result of a call. An item that is not present means the end.
POLYGLUE_WIRE_API abi::Status polyglue_dart_stream_take(dart::Attachment* attachment, abi::Token subscription, std::uint8_t* present, abi::WireCall* call) {
    const dart::Entry entry(attachment);
    return polyglue_stream_take(subscription, present, &call->result, sizeof(call->result), &call->owner, &call->details);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_stream_cancel(dart::Attachment* attachment, abi::Token subscription) {
    const dart::Entry entry(attachment);
    return polyglue_stream_cancel(subscription, nullptr);
}

// Creates a stream that a Dart implementation produces. The attachment keeps the producer until Dart ends it. The key is posted once when the reader leaves.
POLYGLUE_WIRE_API abi::Status polyglue_dart_stream_create(dart::Attachment* attachment, std::uint32_t key, dart::StreamProducer** producer, abi::Token* source) {
    return dart::StreamProducer::create(*attachment, key, *producer, *source);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_stream_demand(const dart::StreamProducer* producer, std::uint32_t key) {
    return producer->watchDemand(key);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_stream_offer(dart::Attachment* attachment, const dart::StreamProducer* producer, const std::uint8_t* bytes, std::uint64_t size, abi::ErrorDetails** details) {
    const dart::Entry entry(attachment);
    const abi::BytesView item{bytes, size};
    return polyglue_stream_offer(producer->token(), &item, sizeof(item), details);
}

// Ends a stream and forgets its producer. A failure without a message ends it with the status alone.
POLYGLUE_WIRE_API abi::Status polyglue_dart_stream_finish(dart::Attachment* attachment, dart::StreamProducer* producer, abi::Status status, abi::BytesView operation, abi::BytesView phase, abi::BytesView message) {
    const dart::Entry entry(attachment);
    abi::ErrorDetails* details = nullptr;

    if (message.size != 0) {
        polyglue_error_details_publish(&details, status, operation, phase, message);
    }

    return dart::StreamProducer::finish(producer, static_cast<Status>(status), details);
}
}
