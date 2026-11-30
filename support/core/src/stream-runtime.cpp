#include "runtime.hpp"

namespace polyglue {

polyglue_status Runtime::createStream(polyglue_token scope, std::uint32_t capacity, polyglue_token& producer, polyglue_token& source) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const auto status = findAdmission(scope, context);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (context->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto producerToken = issue(scope.context, TicketKind::streamProducer);
    const auto sourceToken = issue(scope.context, TicketKind::streamSource);

    if (producerToken.ticket == 0 || sourceToken.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    auto stream = std::make_shared<Stream>(context, capacity);
    streams.emplace(producerToken.ticket, std::pair{TicketKind::streamProducer, stream});

    try {
        streams.emplace(sourceToken.ticket, std::pair{TicketKind::streamSource, stream});
    } catch (...) {
        streams.erase(producerToken.ticket);
        throw;
    }

    producer = producerToken;
    source = sourceToken;
    return POLYGLUE_OK;
}

polyglue_status Runtime::subscribeStream(polyglue_token source, polyglue_token& subscription) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Stream> stream;
    auto status = findStreamLocked(source, TicketKind::streamSource, stream);

    if (status != POLYGLUE_OK) {
        return status;
    }

    if (contexts.at(source.context)->closing) {
        return POLYGLUE_CLOSED_CONTEXT;
    }

    const auto token = issue(source.context, TicketKind::streamSubscription);

    if (token.ticket == 0) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    // The ticket is stored before the single subscription right is claimed, so an allocation failure keeps the right.
    streams.emplace(token.ticket, std::pair{TicketKind::streamSubscription, stream});
    status = stream->subscribe();

    if (status != POLYGLUE_OK) {
        streams.erase(token.ticket);
        return status;
    }

    subscription = token;
    return POLYGLUE_OK;
}

polyglue_status Runtime::findStream(polyglue_token token, TicketKind kind, std::shared_ptr<Stream>& stream) {
    const std::lock_guard lock(storedMutex);
    return findStreamLocked(token, kind, stream);
}

polyglue_status Runtime::releaseStream(polyglue_token ticket) {
    std::shared_ptr<Stream> stream;
    TicketKind kind{};

    {
        const std::lock_guard lock(storedMutex);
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
    if (kind == TicketKind::streamSource) {
        stream->abandonUnclaimed();
    } else if (kind == TicketKind::streamSubscription) {
        (void)stream->cancel();
    } else {
        (void)stream->end(POLYGLUE_PROVIDER_FAILED);
    }

    return POLYGLUE_OK;
}

polyglue_status Runtime::findStreamLocked(polyglue_token token, TicketKind kind, std::shared_ptr<Stream>& stream) const {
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
