#include <algorithm>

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

    streams.emplace(producerToken.ticket, StreamTicket{TicketKind::streamProducer, stream});

    try {
        streams.emplace(sourceToken.ticket, StreamTicket{TicketKind::streamSource, stream});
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
    streams.emplace(token.ticket, StreamTicket{TicketKind::streamSubscription, stream});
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

// A cancel only ends the subscription, so a host that closed can still send it, and the close already ended the stream.
Status Runtime::cancelStream(detail::Token subscription) {
    std::shared_ptr<Stream> stream;
    auto closed = false;

    {
        const std::lock_guard lock(storedMutex);
        const StreamTicket* ticket = nullptr;
        const auto status = findStreamTicket(subscription, TicketKind::streamSubscription, ticket);

        if (status != Status::Ok) {
            return status;
        }

        stream = ticket->stream;
        closed = usable(ticket->holder) != Status::Ok;
    }

    const auto status = stream->cancel();
    return closed ? Status::Ok : status;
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

        const auto status = check(ticket, entry->second.kind);

        if (status != Status::Ok) {
            return status;
        }

        kind = entry->second.kind;
        stream = std::move(entry->second.stream);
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
    const StreamTicket* ticket = nullptr;
    const auto status = findStreamTicket(token, kind, ticket);

    if (status != Status::Ok) {
        return status;
    }

    stream = ticket->stream;
    return usable(ticket->holder);
}

Status Runtime::findStreamTicket(detail::Token token, TicketKind kind, const StreamTicket*& ticket) const {
    const auto status = check(token, kind);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = streams.find(token.ticket);

    if (entry == streams.end() || contexts.find(token.context) == contexts.end()) {
        return Status::StaleHandle;
    }

    ticket = &entry->second;
    return Status::Ok;
}

std::size_t Runtime::countSubscriptions(const Attachment& host) const {
    return static_cast<std::size_t>(std::count_if(streams.begin(), streams.end(), [&host](const auto& entry) { return entry.second.reads(host); }));
}

// Collects the streams the host reads. The caller reserved the space and ends them outside the runtime lock.
void Runtime::collectSubscriptions(const Attachment& host, std::vector<std::shared_ptr<Stream>>& subscriptions) const {
    for (const auto& [ticket, entry] : streams) {
        if (entry.reads(host)) {
            subscriptions.push_back(entry.stream);
        }
    }
}

}  // namespace polyglue
