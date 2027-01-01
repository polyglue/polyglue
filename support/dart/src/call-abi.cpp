#include <polyglue/wire.h>

#include <cstdint>
#include <polyglue/dart/entry.hpp>
#include <polyglue/dart/host.hpp>
#include <polyglue/dart/jobs.hpp>
#include <polyglue/dart/offers.hpp>
#include <polyglue/dart/releaser.hpp>
#include <polyglue/dart/ticket.hpp>
#include <polyglue/dart/watch.hpp>

// Each function that can run code of the app on this thread opens an Entry, so a Dart implementation it reaches runs at once.
namespace abi = polyglue::abi;
namespace dart = polyglue::dart;
using polyglue::Status;

extern "C" {

// Calls a function of a module.
POLYGLUE_WIRE_API abi::Status polyglue_dart_call(dart::Attachment* attachment, abi::Status (*function)(abi::WireCall*), abi::WireCall* call) {
    const dart::Entry entry(attachment);
    return function(call);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_implement(dart::Attachment* attachment, abi::Status (*function)(abi::WireObject*), std::uint32_t key, abi::Token* owner, abi::ErrorDetails** details) {
    return dart::Host::implement(*attachment, function, key, *owner, details);
}

POLYGLUE_WIRE_API std::uint32_t polyglue_dart_key(const dart::Attachment* attachment, std::uint64_t host, std::uint64_t object) {
    return dart::Host::keyOf(*attachment, host, object);
}

// Answers a synchronous call of a Dart implementation.
POLYGLUE_WIRE_API abi::Status polyglue_dart_answer(abi::WireRequest* request, const std::uint8_t* bytes, std::uint64_t size) {
    const abi::BytesView view{bytes, size};
    return polyglue_submit(request->reply, &view, sizeof(view), &request->details);
}

POLYGLUE_WIRE_API void polyglue_dart_refuse(abi::WireRequest* request, abi::Status status, abi::BytesView operation, abi::BytesView phase, abi::BytesView message) {
    polyglue_error_details_publish(&request->details, status, operation, phase, message);
}

// Ends an async call of a Dart implementation. The caller resumes on this thread. The bytes are NULL for a method without a result.
POLYGLUE_WIRE_API abi::Status polyglue_dart_complete(dart::Attachment* attachment, dart::Job* job, const std::uint8_t* bytes, std::uint64_t size, abi::ErrorDetails** details) {
    const dart::Entry entry(attachment);
    return dart::Jobs::complete(*attachment, job, {bytes, size}, details);
}

POLYGLUE_WIRE_API void polyglue_dart_fail(dart::Attachment* attachment, dart::Job* job, abi::Status status, abi::BytesView message) {
    const dart::Entry entry(attachment);
    dart::Jobs::fail(*attachment, job, static_cast<Status>(status), message);
}

// The last release runs the destructor of the object on this thread. A ticket can outlive the attachment of its isolate, and Dart then passes none.
POLYGLUE_WIRE_API abi::Status polyglue_dart_release(dart::Attachment* attachment, std::uint64_t kind, abi::Token token) {
    const dart::Entry entry(attachment);
    return dart::Ticket::release(static_cast<dart::Ticket::Kind>(kind), token);
}

// A native finalizer calls this when the collector drops a ticket. It runs during garbage collection, where a destructor must not reach Dart, so the releaser thread releases the ticket.
POLYGLUE_WIRE_API void polyglue_dart_drop(void* ticket) {
    dart::Releaser::defer(dart::Ticket::drop, ticket);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_async_watch(dart::Attachment* attachment, abi::Token operation, std::uint32_t key) {
    return dart::Watch::arm(*attachment, operation, key, polyglue_async_watch);
}

// Writes the result of a finished operation as the result of a call.
POLYGLUE_WIRE_API abi::Status polyglue_dart_async_take(dart::Attachment* attachment, abi::Token operation, std::uint32_t empty, abi::WireCall* call) {
    const dart::Entry entry(attachment);
    return empty != 0 ? polyglue_async_take(operation, nullptr, 0, nullptr, &call->details) : polyglue_async_take(operation, &call->result, sizeof(call->result), &call->owner, &call->details);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_service_set(dart::Attachment* attachment, const abi::ServiceKey* key, abi::Token owner) {
    const dart::Entry entry(attachment);
    return polyglue_service_set(*key, owner, nullptr);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_service_clear(dart::Attachment* attachment, const abi::ServiceKey* key) {
    const dart::Entry entry(attachment);
    return polyglue_service_clear(*key, nullptr);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_service_get(const abi::ServiceKey* key, abi::Token* owner) {
    return polyglue_service_get(*key, owner, nullptr);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_service_contains(const abi::ServiceKey* key, std::uint8_t* present) {
    return polyglue_service_contains(*key, present, nullptr);
}

// Takes the owner of a Dart class the IDL names, which its first call creates.
POLYGLUE_WIRE_API abi::Status polyglue_dart_service_offer(const dart::Attachment* attachment, const abi::ServiceKey* key, abi::Token owner) {
    return dart::Offers::add(*attachment, *key, owner);
}

// Asks whether the object of an owner also has the interface of the key. An owner of a service can create its implementation.
POLYGLUE_WIRE_API abi::Status polyglue_dart_supports(dart::Attachment* attachment, abi::Token owner, const abi::ServiceKey* key, abi::ErrorDetails** details) {
    const dart::Entry entry(attachment);
    return polyglue_provider_supports(owner, key->contract, key->tableSize, details);
}
}
