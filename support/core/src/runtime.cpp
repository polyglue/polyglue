#include "runtime.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <map>
#include <random>
#include <utility>

#include "library-lease.hpp"

namespace polyglue {

std::array<std::uint64_t, 2> Runtime::newOrigin() {
    std::random_device source;
    std::uniform_int_distribution<std::uint64_t> draw;
    return {draw(source), draw(source)};
}

Runtime::Runtime() : storedOrigin(newOrigin()) {}

// The runtime is never destroyed: provider deleters belong to other languages that may already be gone when static destructors run.
Runtime& Runtime::instance() {
    static auto* const runtime = new Runtime();
    return *runtime;
}

Status Runtime::open(const ContextLimits& limits, bool tracing, detail::Token& control) {
    const std::lock_guard lock(storedMutex);
    auto token = issue(0, TicketKind::context);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    token.context = token.ticket;
    const auto context = std::make_shared<Context>(limits, tracing);
    contexts.emplace(token.context, context);
    context->traced(abi::traceContextOpened);
    control = token;
    return Status::Ok;
}

Status Runtime::releaseContext(detail::Token control) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const auto status = findContext(control, context);

    if (status != Status::Ok) {
        return status;
    }

    if (!context->closing) {
        return Status::InvalidState;
    }

    if (!context->drained()) {
        return Status::DrainPending;
    }

    contexts.erase(control.context);
    return Status::Ok;
}

Status Runtime::create(detail::Token scope, const abi::ProviderDescriptor& descriptor, detail::Token& owner) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Attachment> attachment;
    auto status = check(scope, TicketKind::attachment) == Status::Ok ? findOpenAttachment(scope, attachment) : findAdmission(scope, context);

    if (status != Status::Ok) {
        return status;
    }

    if (attachment) {
        context = attachment->context;
    }

    if (context->closing) {
        return Status::ClosedContext;
    }

    const auto token = issue(scope.context, TicketKind::provider);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    // The ticket is stored before the provider accepts its cookie, so a failed insertion leaves the cookie with the caller.
    auto provider = std::make_shared<Provider>(context, attachment, descriptor);
    const auto entry = storedTickets.emplace(token.ticket, Ticket{token.context, provider}).first;

    if (!provider->accept()) {
        storedTickets.erase(entry);
        return Status::ResourceExhausted;
    }

    context->traced(abi::traceProviderCreated, attachment ? attachment->correlation : 0);
    owner = token;
    return Status::Ok;
}

Status Runtime::referenceContext(detail::Token ticket, detail::Token& reference) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    std::shared_ptr<Provider> provider;
    std::shared_ptr<Attachment> attachment;
    auto status = findAdmission(ticket, context);

    if (status == Status::WrongHandleKind && check(ticket, TicketKind::attachment) == Status::Ok) {
        status = findOpenAttachment(ticket, attachment);
        context = status == Status::Ok ? attachment->context : nullptr;
    } else if (status == Status::WrongHandleKind && check(ticket, TicketKind::streamProducer) == Status::Ok) {
        // A producer offering references exports them in the stream's context.
        std::shared_ptr<Stream> stream;
        status = findStreamLocked(ticket, TicketKind::streamProducer, stream);
        context = status == Status::Ok ? stream->context() : nullptr;
    } else if (status == Status::WrongHandleKind && check(ticket, TicketKind::completion) == Status::Ok) {
        // A provider completing an async operation can export references for its result in the operation's context.
        std::shared_ptr<AsyncOperation> operation;
        status = findAsync(ticket, TicketKind::completion, operation);
        context = status == Status::Ok ? operation->context : nullptr;
    } else if (status == Status::WrongHandleKind && check(ticket, TicketKind::service) == Status::Ok) {
        ServiceTicket service;
        status = findService(ticket, service);
        context = status == Status::Ok ? contexts.at(ticket.context) : nullptr;
    } else if (status == Status::WrongHandleKind) {
        status = findProvider(ticket, TicketKind::provider, provider);
        context = status == Status::Ok ? contexts.at(ticket.context) : nullptr;
    }

    if (status != Status::Ok) {
        return status;
    }

    if (context->closing) {
        return Status::ClosedContext;
    }

    const auto token = issue(ticket.context, TicketKind::contextReference);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    storedReferences.emplace(token.ticket, context);

    if (!context->reserve(ContextCounter::references)) {
        storedReferences.erase(token.ticket);
        return Status::ResourceExhausted;
    }

    reference = token;
    return Status::Ok;
}

Status Runtime::releaseReference(detail::Token reference) {
    const std::lock_guard lock(storedMutex);
    const auto status = check(reference, TicketKind::contextReference);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = storedReferences.find(reference.ticket);

    if (entry == storedReferences.end() || contexts.find(reference.context) == contexts.end() || contexts.at(reference.context) != entry->second) {
        return Status::StaleHandle;
    }

    const auto context = entry->second;
    storedReferences.erase(entry);
    context->retire(context->liveReferences);
    return Status::Ok;
}

Status Runtime::attach(detail::Token scope, const abi::Executor& owner, bool anyThread, detail::Token& attachment) {
    // The core and the library of the adapter stay loaded while the attachment lives. The binding outlives the lock, so a failure returns the lease outside it.
    LibraryLease library;
    const auto kept = LibraryLease::keepCore();
    const auto leased = kept == Status::Ok ? LibraryLease::acquire(reinterpret_cast<const void*>(owner.isCurrent), library) : kept;

    if (leased != Status::Ok) {
        return leased;
    }

    const auto binding = std::make_shared<ExecutorBinding>(owner, std::move(library));
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Context> context;
    const auto status = findAdmission(scope, context);

    if (status != Status::Ok) {
        return status;
    }

    if (context->closing) {
        return Status::ClosedContext;
    }

    const auto token = issue(scope.context, TicketKind::attachment);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    // Allocation and insertion finish before the counter, the executor ownership and the output change, so a failure publishes nothing.
    const auto created = std::make_shared<Attachment>(context, binding, anyThread);
    attachments.emplace(token.ticket, created);

    if (!context->reserve(ContextCounter::attachments)) {
        attachments.erase(token.ticket);
        return Status::ResourceExhausted;
    }

    binding->accept();
    context->traced(abi::traceAttachmentOpened, created->correlation);
    attachment = token;
    return Status::Ok;
}

Status Runtime::bindExecutor(detail::Token token, const std::string& name, const abi::Executor& executor) {
    LibraryLease library;
    const auto leased = LibraryLease::acquire(reinterpret_cast<const void*>(executor.isCurrent), library);

    if (leased != Status::Ok) {
        return leased;
    }

    const auto binding = std::make_shared<ExecutorBinding>(executor, std::move(library));
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Attachment> attachment;
    const auto status = findAttachment(token, attachment);

    if (status != Status::Ok) {
        return status;
    }

    if (attachment->closing) {
        return Status::ClosedAttachment;
    }

    if (name == "owner" || attachment->named.contains(name)) {
        return Status::InvalidState;
    }

    attachment->named.emplace(name, binding);
    binding->accept();
    return Status::Ok;
}

Status Runtime::resolveExecutor(detail::Token token, const std::string& name, AttachmentLease& lease, std::shared_ptr<ExecutorBinding>& executor) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Attachment> attachment;
    const auto status = findAttachment(token, attachment);

    if (status != Status::Ok) {
        return status;
    }

    if (attachment->closing) {
        return Status::ClosedAttachment;
    }

    if (name == "owner") {
        executor = attachment->owner;
        lease.acquire(std::move(attachment));
        return Status::Ok;
    }

    const auto entry = attachment->named.find(name);

    if (entry == attachment->named.end()) {
        return name == "main" ? Status::UnavailablePlatform : Status::InvalidArgument;
    }

    executor = entry->second;
    lease.acquire(std::move(attachment));
    return Status::Ok;
}

Status Runtime::closeAttachment(detail::Token token) {
    std::shared_ptr<Attachment> attachment;
    std::vector<std::shared_ptr<Provider>> displaced;
    std::vector<std::shared_ptr<ServiceObserver>> signaled;
    std::vector<Notification> released;
    std::vector<std::shared_ptr<AsyncWork>> revoked;
    std::vector<std::shared_ptr<Stream>> unread;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findAttachment(token, attachment);

        if (status != Status::Ok) {
            return status;
        }

        // Every allocation happens before the first change, so a failed close leaves the attachment open.
        services.reserveHost(*attachment, displaced, signaled, released);
        displaced.reserve(displaced.capacity() + pendingTransfers(token.context, attachment.get()));
        revoked.reserve(countPrepared(*attachment));
        unread.reserve(countSubscriptions(*attachment));

        if (!attachment->closing) {
            attachment->context->traced(abi::traceAttachmentClosing, attachment->correlation);
        }

        attachment->closing = true;
        services.removeHost(*attachment, displaced, signaled, released);
        revokeTransfers(token.context, attachment.get(), displaced);
        revokePrepared(*attachment, revoked);
        collectSubscriptions(*attachment, unread);
    }

    // Services the attachment hosts, the transfers it sends or receives and the operations prepared for it release their providers, observations and arguments outside the runtime lock.
    displaced.clear();
    released.clear();
    revoked.clear();

    // Every stream the host was reading ends. Its producer learns that nobody reads, and a reader that waits wakes and finds the attachment closed.
    for (const auto& stream : unread) {
        stream->close();
    }

    unread.clear();
    signal(signaled);
    return attachment->drained() ? Status::Ok : Status::DrainPending;
}

Status Runtime::awaitAttachment(detail::Token token, std::uint64_t timeoutMilliseconds) {
    std::shared_ptr<Attachment> attachment;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findAttachment(token, attachment);

        if (status != Status::Ok) {
            return status;
        }

        if (!attachment->closing) {
            return Status::InvalidState;
        }
    }

    const auto drained = attachment->context->await([&attachment] { return attachment->drained(); }, timeoutMilliseconds);
    return drained ? Status::Ok : Status::DrainPending;
}

Status Runtime::releaseAttachment(detail::Token token) {
    std::shared_ptr<Attachment> attachment;
    std::shared_ptr<ExecutorBinding> owner;
    std::map<std::string, std::shared_ptr<ExecutorBinding>> named;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findAttachment(token, attachment);

        if (status != Status::Ok) {
            return status;
        }

        if (!attachment->closing) {
            return Status::InvalidState;
        }

        if (!attachment->drained()) {
            return Status::DrainPending;
        }

        attachments.erase(token.ticket);
        owner.swap(attachment->owner);
        named.swap(attachment->named);
    }

    // The executors and the leases of their libraries end outside the runtime lock and before the context counts the attachment as gone.
    named.clear();
    owner.reset();
    attachment->context->retire(attachment->context->liveAttachments);
    return Status::Ok;
}

// A host holds every ticket it keeps, so its close ends their use. The core issues each ticket unheld, because it can still travel to another host.
Status Runtime::hold(detail::Token token, detail::Token ticket) {
    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Attachment> attachment;
    const auto status = findOpenAttachment(token, attachment);

    if (status != Status::Ok) {
        return status;
    }

    std::shared_ptr<Attachment>* holder = nullptr;
    const auto located = locateHolder(ticket, holder);

    if (located != Status::Ok) {
        return located;
    }

    if (ticket.context != token.context) {
        return Status::InvalidOrigin;
    }

    if (*holder == nullptr) {
        *holder = std::move(attachment);
        return Status::Ok;
    }

    if ((*holder)->closing) {
        return Status::ClosedAttachment;
    }

    if (*holder == attachment) {
        return Status::Ok;
    }

    // A stream has one source, which moves between hosts and is never retained, so its next host takes it over.
    if (check(ticket, TicketKind::streamSource) != Status::Ok) {
        return Status::InvalidOrigin;
    }

    *holder = std::move(attachment);
    return Status::Ok;
}

Status Runtime::locateHolder(detail::Token ticket, std::shared_ptr<Attachment>*& holder) {
    if (check(ticket, TicketKind::service) == Status::Ok) {
        const ServiceTicket* found = nullptr;
        const auto status = findServiceTicket(ticket, found);
        holder = status == Status::Ok ? &serviceTickets.at(ticket.ticket).holder : nullptr;
        return status;
    }

    if (check(ticket, TicketKind::weakProvider) == Status::Ok) {
        const WeakTicket* found = nullptr;
        const auto status = findWeak(ticket, found);
        holder = status == Status::Ok ? &weakTickets.at(ticket.ticket).holder : nullptr;
        return status;
    }

    for (const auto kind : {TicketKind::streamSource, TicketKind::streamSubscription}) {
        if (check(ticket, kind) == Status::Ok) {
            const StreamTicket* found = nullptr;
            const auto status = findStreamTicket(ticket, kind, found);
            holder = status == Status::Ok ? &streams.at(ticket.ticket).holder : nullptr;
            return status;
        }
    }

    const auto kind = check(ticket, TicketKind::lease) == Status::Ok ? TicketKind::lease : TicketKind::provider;
    const Ticket* found = nullptr;
    const auto status = findTicket(ticket, kind, found);
    holder = status == Status::Ok ? &storedTickets.at(ticket.ticket).holder : nullptr;
    return status;
}

// A ticket of a closed host only releases what it names.
Status Runtime::usable(const std::shared_ptr<Attachment>& holder) noexcept {
    return holder != nullptr && holder->closing ? Status::ClosedAttachment : Status::Ok;
}

Status Runtime::awaitContext(detail::Token control, std::uint64_t timeoutMilliseconds) {
    std::shared_ptr<Context> context;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findContext(control, context);

        if (status != Status::Ok) {
            return status;
        }

        if (!context->closing) {
            return Status::InvalidState;
        }
    }

    const auto drained = context->await([&context] { return context->drained(); }, timeoutMilliseconds);
    return drained ? Status::Ok : Status::DrainPending;
}

// Reads every live counter of a context, closing or not, so a check can compare it with a baseline.
Status Runtime::countContext(detail::Token control, abi::ContextCounts& counts) {
    std::shared_ptr<Context> context;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findContext(control, context);

        if (status != Status::Ok) {
            return status;
        }
    }

    counts.providers = context->liveProviders.load(std::memory_order_acquire);
    counts.operations = context->liveOperations.load(std::memory_order_acquire);
    counts.cancellations = context->liveCancellations.load(std::memory_order_acquire);
    counts.values = context->liveValues.load(std::memory_order_acquire);
    counts.references = context->liveReferences.load(std::memory_order_acquire);
    counts.attachments = context->liveAttachments.load(std::memory_order_acquire);
    counts.streams = context->liveStreams.load(std::memory_order_acquire);
    counts.data = context->liveData.load(std::memory_order_acquire);
    counts.ownedBytes = context->ownedBytes.used();
    counts.temporaryBytes = context->temporaryBytes.used();
    counts.queuedBytes = context->queuedBytes.used();
    counts.accessLeases = context->accessLeases.used();
    return Status::Ok;
}

// The reader moves the events out after it leaves the runtime lock, so reading never holds up a call, a release or a close.
Status Runtime::readTrace(detail::Token control, abi::TraceEvent* events, std::uint32_t capacity, std::uint32_t& count, std::uint64_t& dropped) {
    std::shared_ptr<Context> context;

    {
        const std::lock_guard lock(storedMutex);
        const auto status = findContext(control, context);

        if (status != Status::Ok) {
            return status;
        }
    }

    context->trace.read(events, capacity, count, dropped);
    return Status::Ok;
}

Status Runtime::lease(detail::Token owner, std::uint32_t flags, detail::Token& lease) {
    const auto created = createService(owner, nullptr);

    if (created != Status::Ok) {
        return created;
    }

    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Provider> provider;
    const auto dynamic = check(owner, TicketKind::service) == Status::Ok;
    const auto status = dynamic ? findCallable(owner, provider) : findProvider(owner, TicketKind::provider, provider);

    if (status != Status::Ok) {
        return status;
    }

    if (contexts.at(owner.context)->closing) {
        return Status::ClosedContext;
    }

    const auto token = issue(owner.context, TicketKind::lease);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    Ticket ticket{token.context, provider, flags == abi::leaseOneShot};

    if (!ticket.access.acquire(contexts.at(owner.context)->accessLeases, 1)) {
        return Status::ResourceExhausted;
    }

    storedTickets.emplace(token.ticket, std::move(ticket));
    lease = token;
    return Status::Ok;
}

Status Runtime::retain(detail::Token owner, detail::Token& retained) {
    const std::lock_guard lock(storedMutex);

    if (check(owner, TicketKind::service) == Status::Ok) {
        ServiceTicket service;
        const auto status = findService(owner, service);

        if (status != Status::Ok) {
            return status;
        }

        const auto token = issue(owner.context, TicketKind::service);

        if (token.ticket == 0) {
            return Status::ResourceExhausted;
        }

        serviceTickets.emplace(token.ticket, ServiceTicket{token.context, std::move(service.key)});
        retained = token;
        return Status::Ok;
    }

    std::shared_ptr<Provider> provider;
    const auto status = findProvider(owner, TicketKind::provider, provider);

    if (status != Status::Ok) {
        return status;
    }

    if (contexts.at(owner.context)->closing) {
        return Status::ClosedContext;
    }

    const auto token = issue(owner.context, TicketKind::provider);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    storedTickets.emplace(token.ticket, Ticket{token.context, provider});
    retained = token;
    return Status::Ok;
}

// A weak reference names one implementation, so a service reference gives the one its slot holds now, which the first call through the slot would create.
Status Runtime::weaken(detail::Token owner, detail::Token& weak) {
    const auto created = createService(owner, nullptr);

    if (created != Status::Ok) {
        return created;
    }

    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Provider> provider;
    const auto dynamic = check(owner, TicketKind::service) == Status::Ok;
    const auto status = dynamic ? findCallable(owner, provider) : findProvider(owner, TicketKind::provider, provider);

    if (status != Status::Ok) {
        return status;
    }

    const auto token = issue(owner.context, TicketKind::weakProvider);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    weakTickets.emplace(token.ticket, WeakTicket{token.context, provider});
    weak = token;
    return Status::Ok;
}

// An upgrade takes a strong reference atomically, so a provider whose last owner is already gone stays gone and reports absence.
Status Runtime::upgrade(detail::Token weak, detail::Token& owner, std::uint32_t& present) {
    std::shared_ptr<Provider> provider;

    {
        const std::lock_guard lock(storedMutex);
        const WeakTicket* ticket = nullptr;
        auto status = findWeak(weak, ticket);

        if (status == Status::Ok) {
            status = usable(ticket->holder);
        }

        if (status != Status::Ok) {
            return status;
        }

        provider = ticket->provider.lock();
        present = provider ? 1 : 0;

        if (!provider) {
            return Status::Ok;
        }

        const auto context = contexts.find(weak.context);

        if (context == contexts.end() || context->second->closing) {
            present = 0;
            return Status::ClosedContext;
        }

        const auto token = issue(weak.context, TicketKind::provider);

        if (token.ticket == 0) {
            present = 0;
            return Status::ResourceExhausted;
        }

        storedTickets.emplace(token.ticket, Ticket{token.context, provider});
        owner = token;
    }

    // The local reference ends after the lock, so a provider it outlives destroys outside the runtime lock.
    return Status::Ok;
}

Status Runtime::copyWeak(detail::Token weak, detail::Token& copy) {
    const std::lock_guard lock(storedMutex);
    const WeakTicket* ticket = nullptr;
    auto status = findWeak(weak, ticket);

    if (status == Status::Ok) {
        status = usable(ticket->holder);
    }

    if (status != Status::Ok) {
        return status;
    }

    const auto token = issue(weak.context, TicketKind::weakProvider);

    if (token.ticket == 0) {
        return Status::ResourceExhausted;
    }

    weakTickets.emplace(token.ticket, WeakTicket{token.context, ticket->provider});
    copy = token;
    return Status::Ok;
}

Status Runtime::forget(detail::Token weak) {
    const std::lock_guard lock(storedMutex);
    const WeakTicket* ticket = nullptr;
    const auto status = findWeak(weak, ticket);

    if (status != Status::Ok) {
        return status;
    }

    weakTickets.erase(weak.ticket);
    return Status::Ok;
}

Status Runtime::findWeak(detail::Token token, const WeakTicket*& ticket) const {
    const auto status = check(token, TicketKind::weakProvider);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = weakTickets.find(token.ticket);

    if (entry == weakTickets.end() || entry->second.context != token.context) {
        return Status::StaleHandle;
    }

    ticket = &entry->second;
    return Status::Ok;
}

Status Runtime::enter(detail::Token owner, abi::ContractId contract, std::uint32_t tableSize, abi::ProviderCall& call, abi::ErrorDetails** details) {
    const auto created = createService(owner, details);

    if (created != Status::Ok) {
        return created;
    }

    for (;;) {
        std::shared_ptr<Provider> candidate;

        {
            const std::lock_guard lock(storedMutex);
            const auto status = findCallable(owner, candidate);

            if (status != Status::Ok) {
                return status;
            }

            // Providers of an any-thread attachment reach their owner thread themselves, so one lock admits their calls.
            const auto* member = candidate->attachment();

            if (member == nullptr || member->anyThread) {
                return admit(owner, candidate, contract, tableSize, call);
            }
        }

        // The affinity test is foreign code, so it runs before the runtime lock is taken again.
        if (!candidate->attachment()->owner->isCurrent()) {
            return Status::WrongExecutor;
        }

        const std::lock_guard lock(storedMutex);
        std::shared_ptr<Provider> provider;
        const auto status = findCallable(owner, provider);

        if (status != Status::Ok) {
            return status;
        }

        // A dynamic reference can select another provider while the lock is free, and that provider needs its own affinity test.
        if (provider == candidate) {
            return admit(owner, provider, contract, tableSize, call);
        }
    }
}

Status Runtime::admit(detail::Token owner, const std::shared_ptr<Provider>& provider, abi::ContractId contract, std::uint32_t tableSize, abi::ProviderCall& call) {
    if (contexts.at(owner.context)->closing) {
        return Status::ClosedContext;
    }

    // A dynamic reference has no stored ticket. The entry is held by reference because a rehash keeps references valid.
    const auto found = storedTickets.find(owner.ticket);
    auto* entry = found == storedTickets.end() ? nullptr : &found->second;
    const auto oneShot = entry != nullptr && entry->oneShot;

    if (oneShot && entry->consumed) {
        return Status::InvalidState;
    }

    auto* attachment = provider->attachment();

    if (attachment != nullptr && attachment->closing) {
        return Status::ClosedAttachment;
    }

    const auto& descriptor = provider->descriptor();
    const abi::AbiHeader* table = nullptr;
    const auto compatible = selectView(*provider, contract, tableSize, table);

    if (compatible != Status::Ok) {
        return compatible;
    }

    const auto pin = issue(owner.context, TicketKind::invocation);

    if (pin.ticket == 0) {
        return Status::ResourceExhausted;
    }

    Ticket ticket{pin.context, provider};

    if (!ticket.access.acquire(contexts.at(owner.context)->accessLeases, 1)) {
        return Status::ResourceExhausted;
    }

    storedTickets.emplace(pin.ticket, std::move(ticket));

    if (oneShot) {
        entry->consumed = true;
    }

    if (attachment != nullptr) {
        attachment->executions.fetch_add(1, std::memory_order_relaxed);
    }

    call = {pin.abi(), table, descriptor.cookie};
    return Status::Ok;
}

// A support check never enters the provider, so it needs no executor and consumes no one-shot lease.
Status Runtime::supports(detail::Token owner, abi::ContractId contract, std::uint32_t tableSize) {
    const auto created = createService(owner, nullptr);

    if (created != Status::Ok) {
        return created;
    }

    const std::lock_guard lock(storedMutex);
    std::shared_ptr<Provider> provider;
    const auto status = findCallable(owner, provider);

    if (status != Status::Ok) {
        return status;
    }

    const abi::AbiHeader* table = nullptr;
    return selectView(*provider, contract, tableSize, table);
}

Status Runtime::selectView(const Provider& provider, abi::ContractId contract, std::uint32_t tableSize, const abi::AbiHeader*& table) {
    const auto primary = validateContract(provider, contract, tableSize);

    if (primary != Status::IncompatibleContract) {
        table = provider.descriptor().table;
        return primary;
    }

    for (const auto& view : provider.views()) {
        if (std::equal(std::begin(contract.digest), std::end(contract.digest), std::begin(view.contract.digest))) {
            table = view.table;
            return view.table->structSize == tableSize ? Status::Ok : Status::IncompatibleAbi;
        }
    }

    return Status::IncompatibleContract;
}

Status Runtime::validateContract(const Provider& provider, abi::ContractId contract, std::uint32_t tableSize) {
    const auto& descriptor = provider.descriptor();

    if (!std::equal(std::begin(contract.digest), std::end(contract.digest), std::begin(descriptor.contract.digest))) {
        return Status::IncompatibleContract;
    }

    if (descriptor.table->structSize != tableSize) {
        return Status::IncompatibleAbi;
    }

    return Status::Ok;
}

Status Runtime::retire(detail::Token token, TicketKind kind) {
    std::shared_ptr<Provider> provider;

    {
        const std::lock_guard lock(storedMutex);

        if (kind == TicketKind::provider && check(token, TicketKind::service) == Status::Ok) {
            const ServiceTicket* service = nullptr;
            const auto status = findServiceTicket(token, service);

            if (status == Status::Ok) {
                serviceTickets.erase(token.ticket);
            }

            return status;
        }

        const Ticket* ticket = nullptr;
        const auto status = findTicket(token, kind, ticket);

        if (status != Status::Ok) {
            return status;
        }

        provider = ticket->provider;
        storedTickets.erase(token.ticket);
        auto* attachment = provider->attachment();

        if (kind != TicketKind::invocation || attachment == nullptr) {
            return Status::Ok;
        }

        // Only a closing attachment has waiters, and the runtime lock orders its close after this call or before it.
        if (!attachment->closing) {
            attachment->executions.fetch_sub(1, std::memory_order_release);
            return Status::Ok;
        }
    }

    auto* attachment = provider->attachment();
    attachment->context->retire(attachment->executions);
    return Status::Ok;
}

Status Runtime::check(detail::Token token, TicketKind kind) const {
    if (token.ticket == 0) {
        return Status::StaleHandle;
    }

    if (token.origin[0] != storedOrigin[0] || token.origin[1] != storedOrigin[1]) {
        return Status::InvalidOrigin;
    }

    if ((token.ticket & ticketKindMask) != static_cast<std::uint64_t>(kind)) {
        return Status::WrongHandleKind;
    }

    return Status::Ok;
}

Status Runtime::findContext(detail::Token control, std::shared_ptr<Context>& context) const {
    const auto status = check(control, TicketKind::context);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = contexts.find(control.context);

    if (control.ticket != control.context || entry == contexts.end()) {
        return Status::StaleHandle;
    }

    context = entry->second;
    return Status::Ok;
}

Status Runtime::findAttachment(detail::Token token, std::shared_ptr<Attachment>& attachment) const {
    const auto status = check(token, TicketKind::attachment);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = attachments.find(token.ticket);

    if (entry == attachments.end() || contexts.find(token.context) == contexts.end() || contexts.at(token.context) != entry->second->context) {
        return Status::StaleHandle;
    }

    attachment = entry->second;
    return Status::Ok;
}

Status Runtime::findOpenAttachment(detail::Token token, std::shared_ptr<Attachment>& attachment) const {
    const auto status = findAttachment(token, attachment);

    if (status == Status::Ok) {
        return attachment->closing ? Status::ClosedAttachment : Status::Ok;
    }

    return status == Status::StaleHandle && contexts.contains(token.context) ? Status::ClosedAttachment : status;
}

Status Runtime::findAdmission(detail::Token scope, std::shared_ptr<Context>& context) const {
    if (check(scope, TicketKind::contextReference) != Status::Ok) {
        return findContext(scope, context);
    }

    const auto entry = storedReferences.find(scope.ticket);

    if (entry == storedReferences.end() || contexts.find(scope.context) == contexts.end() || contexts.at(scope.context) != entry->second) {
        return Status::StaleHandle;
    }

    context = entry->second;
    return Status::Ok;
}

Status Runtime::findProvider(detail::Token token, TicketKind kind, std::shared_ptr<Provider>& provider) const {
    const Ticket* ticket = nullptr;
    const auto status = findTicket(token, kind, ticket);

    if (status != Status::Ok) {
        return status;
    }

    provider = ticket->provider;
    return usable(ticket->holder);
}

Status Runtime::findTicket(detail::Token token, TicketKind kind, const Ticket*& ticket) const {
    const auto status = check(token, kind);

    if (status != Status::Ok) {
        return status;
    }

    const auto entry = storedTickets.find(token.ticket);

    if (entry == storedTickets.end() || entry->second.context != token.context) {
        return Status::StaleHandle;
    }

    ticket = &entry->second;
    return Status::Ok;
}

detail::Token Runtime::issue(std::uint64_t context, TicketKind kind) {
    if (serial == std::numeric_limits<std::uint64_t>::max() >> ticketKindBits) {
        return {};
    }

    ++serial;
    const auto ticket = (serial << ticketKindBits) | static_cast<std::uint64_t>(kind);
    return {{storedOrigin[0], storedOrigin[1]}, context, ticket};
}

}  // namespace polyglue
