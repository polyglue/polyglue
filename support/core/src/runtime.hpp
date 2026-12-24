#ifndef POLYGLUE_RUNTIME_HPP
#define POLYGLUE_RUNTIME_HPP

#include <polyglue/async.h>
#include <polyglue/error-details.h>
#include <polyglue/value.h>

#include <array>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <polyglue/status.hpp>
#include <polyglue/token.hpp>
#include <string>
#include <unordered_map>
#include <vector>

#include "async-ticket.hpp"
#include "attachment-lease.hpp"
#include "attachment.hpp"
#include "cancellation-ticket.hpp"
#include "context.hpp"
#include "data-storage.hpp"
#include "notification.hpp"
#include "service-key.hpp"
#include "service-observer.hpp"
#include "service-slots.hpp"
#include "service-ticket.hpp"
#include "stream-ticket.hpp"
#include "stream.hpp"
#include "ticket-kind.hpp"
#include "ticket.hpp"
#include "token-output.hpp"
#include "transfer-ticket.hpp"
#include "value-capture.hpp"
#include "value-ticket.hpp"
#include "weak-ticket.hpp"

namespace polyglue {

class Runtime {
   public:
    static Runtime& instance();

    Status open(const ContextLimits& limits, bool tracing, detail::Token& control);
    Status close(detail::Token control);
    Status releaseContext(detail::Token control);
    Status create(detail::Token scope, const abi::ProviderDescriptor& descriptor, detail::Token& owner);
    Status referenceContext(detail::Token ticket, detail::Token& reference);
    Status releaseReference(detail::Token reference);
    Status createStream(detail::Token scope, std::uint32_t capacity, detail::Token& producer, detail::Token& source);
    Status subscribeStream(detail::Token source, detail::Token& subscription);
    Status findStream(detail::Token token, TicketKind kind, std::shared_ptr<Stream>& stream);
    Status cancelStream(detail::Token subscription);
    Status releaseStream(detail::Token ticket);
    Status createData(detail::Token scope, std::shared_ptr<DataStorage> storage, detail::Token& owner);
    Status deriveData(detail::Token owner, std::uint64_t offset, std::uint64_t length, bool whole, detail::Token& derived);
    Status findData(detail::Token owner, DataTicket& ticket);
    Status beginDataAccess(detail::Token owner, bool write, DataTicket& ticket);
    void endDataAccess(const DataTicket& ticket, bool write);
    Status releaseData(detail::Token owner);
    Status revokeData(detail::Token owner);
    Status admitData(detail::Token scope, std::shared_ptr<Context>& context);
    Status attach(detail::Token scope, const abi::Executor& owner, bool anyThread, detail::Token& attachment);
    Status bindExecutor(detail::Token attachment, const std::string& name, const abi::Executor& executor);
    Status resolveExecutor(detail::Token attachment, const std::string& name, AttachmentLease& lease, std::shared_ptr<ExecutorBinding>& executor);
    Status closeAttachment(detail::Token attachment);
    Status awaitAttachment(detail::Token attachment, std::uint64_t timeoutMilliseconds);
    Status releaseAttachment(detail::Token attachment);
    Status hold(detail::Token attachment, detail::Token ticket);
    Status awaitContext(detail::Token control, std::uint64_t timeoutMilliseconds);
    Status countContext(detail::Token control, abi::ContextCounts& counts);
    Status readTrace(detail::Token control, abi::TraceEvent* events, std::uint32_t capacity, std::uint32_t& count, std::uint64_t& dropped);
    Status retain(detail::Token owner, detail::Token& retained);
    Status lease(detail::Token owner, std::uint32_t flags, detail::Token& lease);
    Status weaken(detail::Token owner, detail::Token& weak);
    Status upgrade(detail::Token weak, detail::Token& owner, std::uint32_t& present);
    Status forget(detail::Token weak);
    Status copyWeak(detail::Token weak, detail::Token& copy);
    Status createTransfer(detail::Token owner, detail::Token destination, detail::Token& transfer);
    Status claimTransfer(detail::Token transfer, detail::Token destination, detail::Token& owner);
    Status abandonTransfer(detail::Token transfer);
    Status enter(detail::Token owner, abi::ContractId contract, std::uint32_t tableSize, abi::ProviderCall& call, abi::ErrorDetails** details);
    Status supports(detail::Token owner, abi::ContractId contract, std::uint32_t tableSize);
    Status retire(detail::Token ticket, TicketKind kind);

    Status validateAsyncBinding(detail::Token control, detail::Token provider, abi::ContractId contract, std::uint32_t tableSize);
    Status prepare(detail::Token control, detail::Token provider, abi::ContractId contract, std::uint32_t tableSize, abi::ContractId operationContract, abi::AsyncEntry entry, abi::AsyncPayload& arguments, detail::Token& prepared);
    Status start(detail::Token prepared, const detail::Token* cancellation, TokenOutput operation);
    Status asyncRelease(detail::Token token, TicketKind kind);
    Status cancel(detail::Token operation);
    Status observe(detail::Token operation, Status& terminal);
    Status watch(detail::Token operation, abi::Notification& notification);
    Status complete(detail::Token completion, abi::ContractId operationContract, Status status, abi::AsyncPayload& payload);
    Status retainCompletion(detail::Token completion, detail::Token& retained);
    Status executionCancelled(detail::Token execution, std::uint8_t& cancelled);
    Status executionEnd(detail::Token execution);
    Status watchExecution(detail::Token execution, abi::Notification& notification);
    Status claimDelivery(detail::Token operation, abi::ContractId operationContract, abi::AsyncDelivery& delivery);
    Status commitDelivery(detail::Token delivery, Status materialized);
    Status createCancellation(detail::Token control, detail::Token& source);
    Status retainCancellation(detail::Token owner, TicketKind kind, detail::Token& token);
    Status requestCancellation(detail::Token source);
    Status cancellationRequested(detail::Token token, std::uint8_t& requested);
    Status subscribeCancellation(detail::Token token, abi::Notification& notification, detail::Token& observer);
    Status releaseCancellation(detail::Token token, TicketKind kind);
    Status captureValue(detail::Token scope, abi::ValueKind kind, std::uint64_t size, ValueCapture capture, const void* input, detail::Token& owner);
    Status readValue(detail::Token owner, abi::ValueKind kind, abi::ValueReader reader, void* cookie);
    Status releaseValue(detail::Token owner);

    Status processContext(detail::Token& context);
    Status setService(const ServiceKey& key, detail::Token provider);
    Status clearService(const ServiceKey& key);
    Status getService(const ServiceKey& key, detail::Token& owner);
    Status containsService(const ServiceKey& key, std::uint8_t& present);
    Status notifyService(const ServiceKey& key);
    Status observeService(detail::Token scope, const ServiceKey& key, abi::Notification& notification, detail::Token& observation);
    Status closeObservation(detail::Token observation);

   private:
    static constexpr auto ticketKindBits = 5;
    static constexpr auto ticketKindMask = (std::uint64_t{1} << ticketKindBits) - 1;

    static std::array<std::uint64_t, 2> newOrigin();

    Runtime();

    Status check(detail::Token token, TicketKind kind) const;
    Status findContext(detail::Token control, std::shared_ptr<Context>& context) const;
    Status findAdmission(detail::Token scope, std::shared_ptr<Context>& context) const;
    Status findAttachment(detail::Token token, std::shared_ptr<Attachment>& attachment) const;
    // A host uses its attachment token after another thread may have closed and released that attachment, so a use of one that is gone fails as a closed one does.
    Status findOpenAttachment(detail::Token token, std::shared_ptr<Attachment>& attachment) const;
    Status findStreamLocked(detail::Token token, TicketKind kind, std::shared_ptr<Stream>& stream) const;
    Status findDataLocked(detail::Token owner, DataTicket& ticket) const;
    static Status usable(const std::shared_ptr<Attachment>& holder) noexcept;
    Status locateHolder(detail::Token ticket, std::shared_ptr<Attachment>*& holder);
    Status findTicket(detail::Token token, TicketKind kind, const Ticket*& ticket) const;
    Status findStreamTicket(detail::Token token, TicketKind kind, const StreamTicket*& ticket) const;
    Status findWeak(detail::Token token, const WeakTicket*& ticket) const;
    Status findServiceTicket(detail::Token token, const ServiceTicket*& ticket) const;
    Status findProvider(detail::Token token, TicketKind kind, std::shared_ptr<Provider>& provider) const;
    Status createService(detail::Token owner, abi::ErrorDetails** details);
    static void publishCreation(abi::ErrorDetails** details, Status status, const std::string& identity, const std::string& message);
    Status findCallable(detail::Token token, std::shared_ptr<Provider>& provider) const;
    Status findScope(detail::Token scope, std::shared_ptr<Context>& context, std::shared_ptr<Attachment>& attachment) const;
    Status findService(detail::Token token, ServiceTicket& ticket) const;
    Status findTransfer(detail::Token transfer, detail::Token destination, std::shared_ptr<Attachment>& target) const;
    std::size_t pendingTransfers(std::uint64_t context, const Attachment* attachment) const;
    static bool revocable(const TransferTicket& transfer, std::uint64_t context, const Attachment* attachment) noexcept;
    void revokeTransfers(std::uint64_t context, const Attachment* attachment, std::vector<std::shared_ptr<Provider>>& revoked);
    Status openProcessContext();
    bool isProcessContext(std::uint64_t context) const noexcept;
    void signal(std::vector<std::shared_ptr<ServiceObserver>>& observers);
    Status admit(detail::Token owner, const std::shared_ptr<Provider>& provider, abi::ContractId contract, std::uint32_t tableSize, abi::ProviderCall& call);
    Status findAsync(detail::Token token, TicketKind kind, std::shared_ptr<AsyncOperation>& operation) const;
    Status findCancellation(detail::Token token, TicketKind kind, const CancellationTicket*& ticket) const;
    Status findValue(detail::Token owner, std::shared_ptr<ValueBuffer>& value) const;
    void dispatchCancellation(CancellationObserver& observer);
    void dispatchStop(AsyncOperation& operation);
    static std::size_t countPrepared(const Attachment& host);
    std::size_t countSubscriptions(const Attachment& host) const;
    void collectSubscriptions(const Attachment& host, std::vector<std::shared_ptr<Stream>>& subscriptions) const;
    static void revokePrepared(const Attachment& host, std::vector<std::shared_ptr<AsyncWork>>& revoked);
    Status findAsyncBinding(detail::Token control, detail::Token owner, abi::ContractId contract, std::uint32_t tableSize, std::shared_ptr<Context>& context, std::shared_ptr<Provider>& provider, const abi::AbiHeader*& table) const;
    static Status validateContract(const Provider& provider, abi::ContractId contract, std::uint32_t tableSize);
    static Status selectView(const Provider& provider, abi::ContractId contract, std::uint32_t tableSize, const abi::AbiHeader*& table);
    void discardUnclaimed(AsyncOperation& operation, AsyncPayload& discarded);
    detail::Token issue(std::uint64_t context, TicketKind kind);

    const std::array<std::uint64_t, 2> storedOrigin;
    std::mutex storedMutex;
    std::condition_variable storedDataDrained;
    std::uint64_t serial = 0;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> contexts;
    std::unordered_map<std::uint64_t, Ticket> storedTickets;
    std::unordered_map<std::uint64_t, AsyncTicket> asyncTickets;
    std::unordered_map<std::uint64_t, CancellationTicket> cancellationTickets;
    std::unordered_map<std::uint64_t, ValueTicket> valueTickets;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> storedReferences;
    std::unordered_map<std::uint64_t, std::shared_ptr<Attachment>> attachments;
    std::unordered_map<std::uint64_t, StreamTicket> streams;
    std::unordered_map<std::uint64_t, DataTicket> storedData;
    std::unordered_map<std::uint64_t, ServiceTicket> serviceTickets;
    std::unordered_map<std::uint64_t, WeakTicket> weakTickets;
    std::unordered_map<std::uint64_t, TransferTicket> transferTickets;
    std::unordered_map<std::uint64_t, std::shared_ptr<ServiceObserver>> observationTickets;
    ServiceSlots services;
    detail::Token processControl{};
};

}  // namespace polyglue

#endif
