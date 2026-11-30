#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::create_stream(polyglue_token scope, std::uint32_t capacity, polyglue_token& producer, polyglue_token& source) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Context> context;
    const auto status = find_admission(scope, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto producer_token = issue(scope.context, TicketKind::stream_producer);
    const auto source_token = issue(scope.context, TicketKind::stream_source);

    if (producer_token.ticket == 0 || source_token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    auto stream = std::make_shared<Stream>(context, capacity);
    streams.emplace(producer_token.ticket, std::pair{TicketKind::stream_producer, stream});

    try {
        streams.emplace(source_token.ticket, std::pair{TicketKind::stream_source, stream});
    } catch (...) {
        streams.erase(producer_token.ticket);
        throw;
    }

    producer = producer_token;
    source = source_token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::subscribe_stream(polyglue_token source, polyglue_token& subscription) {
    const std::lock_guard lock(stored_mutex);
    std::shared_ptr<Stream> stream;
    auto status = find_stream_locked(source, TicketKind::stream_source, stream);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (contexts.at(source.context)->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto token = issue(source.context, TicketKind::stream_subscription);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    // The ticket is stored before the single subscription right is claimed, so an allocation failure keeps the right.
    streams.emplace(token.ticket, std::pair{TicketKind::stream_subscription, stream});
    status = stream->subscribe();

    if (status != POLYGLUE_OK) {
        streams.erase(token.ticket);
        return status;
    }

    subscription = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::find_stream(polyglue_token token, TicketKind kind, std::shared_ptr<Stream>& stream) {
    const std::lock_guard lock(stored_mutex);
    return find_stream_locked(token, kind, stream);
}

polyglue_status Runtime::release_stream(polyglue_token ticket) {
    std::shared_ptr<Stream> stream;
    TicketKind kind{};

    {
        const std::lock_guard lock(stored_mutex);
        const auto entry = streams.find(ticket.ticket);

        if (entry == streams.end()) {
            return POLYGLUE_STALE_HANDLE;
        }

        const auto status = check(ticket, entry->second.first);

        if (status != POLYGLUE_OK) {
            return status;
        }

        kind = entry->second.first;
        stream = std::move(entry->second.second);
        streams.erase(entry);
    }

    // Releasing an unclaimed source abandons it, a live subscription is cancelled and an unended producer fails the stream.
    if (kind == TicketKind::stream_source) {
        stream->abandon_unclaimed();
    } else if (kind == TicketKind::stream_subscription) {
        (void)stream->cancel();
    } else {
        (void)stream->end(POLYGLUE_PROVIDER_FAILED);
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::find_stream_locked(polyglue_token token, TicketKind kind, std::shared_ptr<Stream>& stream) const {
    const auto status = check(token, kind);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const auto entry = streams.find(token.ticket);

    if (entry == streams.end() || contexts.find(token.context) == contexts.end()) {
        return POLYGLUE_STALE_HANDLE;
    }

    stream = entry->second.second;
    return POLYGLUE_OK;
}

}  // namespace polyglue
