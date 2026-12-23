#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "runtime.hpp"

namespace polyglue {

Status Runtime::createTransfer(detail::Token owner, detail::Token destination, detail::Token& transfer) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Provider> provider;
    const auto found = findProvider(owner, TicketKind::provider, provider);

    if (found != Status::Ok) {
        return found;
    }

    std::shared_ptr<Attachment> target;
    const auto located = findAttachment(destination, target);

    if (located != Status::Ok) {
        return located;
    }

    auto* source = provider->attachment();

    // A transfer crosses attachments of one context. A holder in the same attachment retains the owner instead.
    if (destination.context != owner.context || source == target.get()) {
        return Status::InvalidArgument;
    }

    if (contexts.at(owner.context)->closing) {
        return Status::ClosedContext;
    }

    if (target->closing || (source != nullptr && source->closing)) {
        return Status::ClosedAttachment;
    }

    const auto token = issue(owner.context, TicketKind::transfer);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    transferTickets.emplace(token.ticket, TransferTicket{token.context, provider, destination.ticket, source, target});
    transfer = token;
    return Status::Ok;
}

Status Runtime::claimTransfer(detail::Token transfer, detail::Token destination, detail::Token& owner) {
    AttachmentLease lease;
    std::shared_ptr<Attachment> target;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findTransfer(transfer, destination, target);

        if (status != Status::Ok) {
            return status;
        }

        lease.acquire(target);
    }

    // The affinity test is foreign code, so it runs outside the runtime lock, and a failed test leaves the transfer available.
    if (!target->anyThread && !target->owner->isCurrent()) {
        return Status::WrongExecutor;
    }

    const std::lock_guard lock(storedMutex);
    const auto status = findTransfer(transfer, destination, target);

    if (status != Status::Ok) {
        return status;
    }

    const auto token = issue(transfer.context, TicketKind::provider);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    // The owner is published before the transfer retires, so a failed allocation leaves the transfer available.
    const auto entry = transferTickets.find(transfer.ticket);
    storedTickets.emplace(token.ticket, Ticket{token.context, entry->second.provider});
    transferTickets.erase(entry);
    owner = token;
    return Status::Ok;
}

Status Runtime::abandonTransfer(detail::Token transfer) {
    std::shared_ptr<Provider> released;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = check(transfer, TicketKind::transfer);

        if (status != Status::Ok) {
            return status;
        }

        const auto entry = transferTickets.find(transfer.ticket);

        if (entry == transferTickets.end() || entry->second.context != transfer.context) {
            return Status::StaleHandle;
        }

        released = std::move(entry->second.provider);
        transferTickets.erase(entry);
    }

    // The last owner can destroy the provider, which runs foreign code, so the release happens outside the runtime lock.
    released.reset();
    return Status::Ok;
}

Status Runtime::findTransfer(detail::Token transfer, detail::Token destination, std::shared_ptr<Attachment>& target) const {
    const auto status = check(transfer, TicketKind::transfer);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = transferTickets.find(transfer.ticket);

    if (entry == transferTickets.end() || entry->second.context != transfer.context) {
        return Status::StaleHandle;
    }

    // Only the attachment the transfer names can claim it. A wrong claimant leaves the transfer available.
    if (destination.ticket != entry->second.destination || destination.context != transfer.context || check(destination, TicketKind::attachment) != Status::Ok) {
        return Status::InvalidArgument;
    }

    // A revoked transfer can outlive its released context until its holder abandons it.
    const auto context = contexts.find(transfer.context);

    if (context == contexts.end() || context->second->closing) {
        return Status::ClosedContext;
    }

    if (entry->second.provider == nullptr) {
        return Status::ClosedAttachment;
    }

    target = entry->second.target;
    return Status::Ok;
}

bool Runtime::revocable(const TransferTicket& transfer, std::uint64_t context, const Attachment* attachment) noexcept {
    return transfer.context == context && transfer.provider != nullptr && (attachment == nullptr || transfer.source == attachment || transfer.target.get() == attachment);
}

std::size_t Runtime::pendingTransfers(std::uint64_t context, const Attachment* attachment) const {
    return static_cast<std::size_t>(std::count_if(transferTickets.begin(), transferTickets.end(), [context, attachment](const auto& entry) { return revocable(entry.second, context, attachment); }));
}

// The caller reserved the space for every pending transfer, so a revocation never fails halfway.
void Runtime::revokeTransfers(std::uint64_t context, const Attachment* attachment, std::vector<std::shared_ptr<Provider>>& revoked) {
    for (auto& [ticket, transfer] : transferTickets) {
        if (!revocable(transfer, context, attachment)) {
            continue;
        }

        revoked.push_back(std::move(transfer.provider));
        transfer.source = nullptr;
        transfer.target.reset();
    }
}

}  // namespace polyglue
