#include "runtime.hpp"

namespace polyglue {

pg_status Runtime::create_stream(pg_token scope, std::uint32_t capacity, pg_token& producer, pg_token& source) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Context> context;
    const auto status = find_admission(scope, context);

    if (status != PG_OK) {
        return status;
    }

    if (context->closing) {
        return PG_CLOSED_CONTEXT;
    }

    const auto producer_token = issue(scope.context, TicketKind::stream_producer);
    const auto source_token = issue(scope.context, TicketKind::stream_source);

    if (producer_token.ticket == 0 || source_token.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    auto stream = std::make_shared<Stream>(context, capacity);
    streams_.emplace(producer_token.ticket, std::pair{TicketKind::stream_producer, stream});

    try {
        streams_.emplace(source_token.ticket, std::pair{TicketKind::stream_source, stream});
    } catch (...) {
        streams_.erase(producer_token.ticket);
        throw;
    }

    producer = producer_token;
    source = source_token;
    return PG_OK;
}

pg_status Runtime::subscribe_stream(pg_token source, pg_token& subscription) {
    const std::lock_guard lock(mutex_);
    std::shared_ptr<Stream> stream;
    auto status = find_stream_locked(source, TicketKind::stream_source, stream);

    if (status != PG_OK) {
        return status;
    }

    if (contexts_.at(source.context)->closing) {
        return PG_CLOSED_CONTEXT;
    }

    const auto token = issue(source.context, TicketKind::stream_subscription);

    if (token.ticket == 0) {
        return PG_RESOURCE_EXHAUSTED;
    }

    // The ticket is stored before the single subscription right is claimed, so an allocation failure keeps the right.
    streams_.emplace(token.ticket, std::pair{TicketKind::stream_subscription, stream});
    status = stream->subscribe();

    if (status != PG_OK) {
        streams_.erase(token.ticket);
        return status;
    }

    subscription = token;
    return PG_OK;
}

pg_status Runtime::find_stream(pg_token token, TicketKind kind, std::shared_ptr<Stream>& stream) {
    const std::lock_guard lock(mutex_);
    return find_stream_locked(token, kind, stream);
}

pg_status Runtime::release_stream(pg_token ticket) {
    std::shared_ptr<Stream> stream;
    TicketKind kind{};

    {
        const std::lock_guard lock(mutex_);
        const auto entry = streams_.find(ticket.ticket);

        if (entry == streams_.end()) {
            return PG_STALE_HANDLE;
        }

        const auto status = check(ticket, entry->second.first);

        if (status != PG_OK) {
            return status;
        }

        kind = entry->second.first;
        stream = std::move(entry->second.second);
        streams_.erase(entry);
    }

    // Releasing an unclaimed source abandons it, a live subscription is cancelled and an unended producer fails the stream.
    if (kind == TicketKind::stream_source) {
        stream->abandon_unclaimed();
    } else if (kind == TicketKind::stream_subscription) {
        (void)stream->cancel();
    } else {
        (void)stream->end(PG_PROVIDER_FAILED);
    }

    return PG_OK;
}

pg_status Runtime::find_stream_locked(pg_token token, TicketKind kind, std::shared_ptr<Stream>& stream) const {
    const auto status = check(token, kind);

    if (status != PG_OK) {
        return status;
    }

    const auto entry = streams_.find(token.ticket);

    if (entry == streams_.end() || contexts_.find(token.context) == contexts_.end()) {
        return PG_STALE_HANDLE;
    }

    stream = entry->second.second;
    return PG_OK;
}

}  // namespace polyglue
