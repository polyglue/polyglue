#ifndef POLYGLUE_DART_TICKET_HPP
#define POLYGLUE_DART_TICKET_HPP

#include <polyglue/async.h>
#include <polyglue/data.h>
#include <polyglue/stream.h>
#include <polyglue/value.h>

#include <cstdint>
#include <cstdlib>

namespace polyglue::dart {

// A ticket of the runtime that a Dart object owns, in storage Dart allocated.
struct Ticket {
    // The order of TicketKind in Dart.
    enum class Kind : std::uint64_t {
        Provider,
        Weak,
        Data,
        Stream,
        Operation,
        Value,
    };

    abi::Token token;
    Kind kind;

    static Status release(Kind kind, abi::Token token) noexcept {
        switch (kind) {
            case Kind::Provider:
                return static_cast<Status>(polyglue_provider_release(token, nullptr));
            case Kind::Weak:
                return static_cast<Status>(polyglue_weak_release(token, nullptr));
            case Kind::Data:
                return static_cast<Status>(polyglue_data_release(token, nullptr));
            case Kind::Stream:
                return static_cast<Status>(polyglue_stream_release(token, nullptr));
            case Kind::Operation:
                return static_cast<Status>(polyglue_async_operation_release(token, nullptr));
            case Kind::Value:
                return static_cast<Status>(polyglue_value_release(token, nullptr));
        }

        return Status::InvalidArgument;
    }

    // Releases the ticket of an object the collector dropped, which nobody waits for.
    static void drop(void* storage) noexcept {
        const auto* ticket = static_cast<const Ticket*>(storage);
        (void)release(ticket->kind, ticket->token);
        std::free(storage);
    }
};

}  // namespace polyglue::dart

#endif
