#include "runtime.hpp"

namespace polyglue {

Status Runtime::createStream(detail::Token scope, std::uint32_t capacity, detail::Token& producer, detail::Token& source) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const auto status = findAdmission(scope, context);

    if (status != Status::Ok) {
        return status;
    }

    if (context->closing) {
        return Status::ClosedContext;
    }

    const auto producerToken = issue(scope.context, TicketKind::streamProducer);
    const auto sourceToken = issue(scope.context, TicketKind::streamSource);

    if (producerToken.ticket == 0 || sourceToken.ticket == 0) {
        return Status::ResourceExhausted;
    }

    auto stream = std::make_shared<Stream>(context, capacity);

    if (!stream->counted()) {
        return Status::ResourceExhausted;
    }

    streams.emplace(producerToken.ticket, std::pair{TicketKind::streamProducer, stream});

    try {
        streams.emplace(sourceToken.ticket, std::pair{TicketKind::streamSource, stream});
    } catch (...) {
        streams.erase(producerToken.ticket);
        throw;
    }

    producer = producerToken;
    source = sourceToken;
    return Status::Ok;
}

Status Runtime::subscribeStream(detail::Token source, detail::Token& subscription) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Stream> stream;
    auto status = findStreamLocked(source, TicketKind::streamSource, stream);

    if (status != Status::Ok) {
        return status;
    }

    if (contexts.at(source.context)->closing) {
        return Status::ClosedContext;
    }

    const auto token = issue(source.context, TicketKind::streamSubscription);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    // The ticket is stored before the single subscription right is claimed, so an allocation failure keeps the right.
    streams.emplace(token.ticket, std::pair{TicketKind::streamSubscription, stream});
    status = stream->subscribe();

    if (status != Status::Ok) {
        streams.erase(token.ticket);
        return status;
    }

    subscription = token;
    return Status::Ok;
}

Status Runtime::findStream(detail::Token token, TicketKind kind, std::shared_ptr<Stream>& stream) {
    const std::lock_guard lock(storedMutex);
    return findStreamLocked(token, kind, stream);
}

Status Runtime::releaseStream(detail::Token ticket) {
    std::shared_ptr<Stream> stream;
    TicketKind kind{};

    {
        const std::lock_guard lock(storedMutex);
        const auto entry = streams.find(ticket.ticket);

        if (entry == streams.end()) {
            return Status::StaleHandle;
        }

        const auto status = check(ticket, entry->second.first);

        if (status != Status::Ok) {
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
        abi::AsyncPayload failure{};
        (void)stream->end(Status::ProviderFailed, failure);
    }

    return Status::Ok;
}

Status Runtime::findStreamLocked(detail::Token token, TicketKind kind, std::shared_ptr<Stream>& stream) const {
    const auto status = check(token, kind);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = streams.find(token.ticket);

    if (entry == streams.end() || contexts.find(token.context) == contexts.end()) {
        return Status::StaleHandle;
    }

    stream = entry->second.second;
    return Status::Ok;
}

}  // namespace polyglue
