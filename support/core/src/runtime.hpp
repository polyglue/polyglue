#ifndef POLYGLUE_RUNTIME_HPP
#define POLYGLUE_RUNTIME_HPP

#include <polyglue/async.h>
#include <polyglue/value.h>

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "async-ticket.hpp"
#include "attachment.hpp"
#include "cancellation-ticket.hpp"
#include "context.hpp"
#include "data-storage.hpp"
#include "notification.hpp"
#include "service-key.hpp"
#include "service-observer.hpp"
#include "service-slots.hpp"
#include "service-ticket.hpp"
#include "stream.hpp"
#include "ticket-kind.hpp"
#include "ticket.hpp"
#include "value-capture.hpp"
#include "value-ticket.hpp"

namespace polyglue {

class Runtime {
   public:
    static Runtime& instance();

    polyglue_status open(polyglue_token& control);
    polyglue_status close(polyglue_token control);
    polyglue_status releaseContext(polyglue_token control);
    polyglue_status create(polyglue_token scope, const polyglue_provider_descriptor& descriptor, polyglue_token& owner);
    polyglue_status referenceContext(polyglue_token ticket, polyglue_token& reference);
    polyglue_status releaseReference(polyglue_token reference);
    polyglue_status createStream(polyglue_token scope, std::uint32_t capacity, polyglue_token& producer, polyglue_token& source);
    polyglue_status subscribeStream(polyglue_token source, polyglue_token& subscription);
    polyglue_status findStream(polyglue_token token, TicketKind kind, std::shared_ptr<Stream>& stream);
    polyglue_status releaseStream(polyglue_token ticket);
    polyglue_status createData(polyglue_token scope, std::shared_ptr<DataStorage> storage, polyglue_token& owner);
    polyglue_status deriveData(polyglue_token owner, std::uint64_t offset, std::uint64_t length, bool whole, polyglue_token& derived);
    polyglue_status findData(polyglue_token owner, DataTicket& ticket);
    polyglue_status beginDataAccess(polyglue_token owner, bool write, DataTicket& ticket);
    void endDataAccess(const DataTicket& ticket, bool write);
    polyglue_status releaseData(polyglue_token owner);
    polyglue_status admitData(polyglue_token scope, std::shared_ptr<Context>& context);
    polyglue_status attach(polyglue_token scope, const polyglue_executor& owner, polyglue_token& attachment);
    polyglue_status bindExecutor(polyglue_token attachment, const std::string& name, const polyglue_executor& executor);
    polyglue_status resolveExecutor(polyglue_token attachment, const std::string& name, std::shared_ptr<ExecutorBinding>& executor);
    polyglue_status closeAttachment(polyglue_token attachment);
    polyglue_status awaitAttachment(polyglue_token attachment, std::uint64_t timeoutMilliseconds);
    polyglue_status releaseAttachment(polyglue_token attachment);
    polyglue_status awaitContext(polyglue_token control, std::uint64_t timeoutMilliseconds);
    polyglue_status retain(polyglue_token owner, polyglue_token& retained);
    polyglue_status lease(polyglue_token owner, std::uint32_t flags, polyglue_token& lease);
    polyglue_status enter(polyglue_token owner, polyglue_contract_id contract, std::uint32_t tableSize, polyglue_provider_call& call);
    polyglue_status supports(polyglue_token owner, polyglue_contract_id contract, std::uint32_t tableSize);
    polyglue_status retire(polyglue_token ticket, TicketKind kind);

    polyglue_status validateAsyncBinding(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t tableSize);
    polyglue_status prepare(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t tableSize, polyglue_contract_id operationContract, polyglue_async_entry entry, polyglue_async_payload& arguments, polyglue_token& prepared);
    polyglue_status start(polyglue_token prepared, const polyglue_token* cancellation, polyglue_token& operation);
    polyglue_status asyncRelease(polyglue_token token, TicketKind kind);
    polyglue_status cancel(polyglue_token operation);
    polyglue_status observe(polyglue_token operation, polyglue_status& terminal);
    polyglue_status watch(polyglue_token operation, polyglue_notification& notification);
    polyglue_status complete(polyglue_token completion, polyglue_contract_id operationContract, polyglue_status status, polyglue_async_payload& payload);
    polyglue_status retainCompletion(polyglue_token completion, polyglue_token& retained);
    polyglue_status executionCancelled(polyglue_token execution, std::uint8_t& cancelled);
    polyglue_status executionEnd(polyglue_token execution);
    polyglue_status claimDelivery(polyglue_token operation, polyglue_contract_id operationContract, polyglue_async_delivery& delivery);
    polyglue_status commitDelivery(polyglue_token delivery, polyglue_status materialized);
    polyglue_status createCancellation(polyglue_token control, polyglue_token& source);
    polyglue_status retainCancellation(polyglue_token owner, TicketKind kind, polyglue_token& token);
    polyglue_status requestCancellation(polyglue_token source);
    polyglue_status cancellationRequested(polyglue_token token, std::uint8_t& requested);
    polyglue_status subscribeCancellation(polyglue_token token, polyglue_notification& notification, polyglue_token& observer);
    polyglue_status releaseCancellation(polyglue_token token, TicketKind kind);
    polyglue_status captureValue(polyglue_token scope, polyglue_value_kind kind, std::uint64_t size, ValueCapture capture, const void* input, polyglue_token& owner);
    polyglue_status readValue(polyglue_token owner, polyglue_value_kind kind, polyglue_value_reader reader, void* cookie);
    polyglue_status releaseValue(polyglue_token owner);

    polyglue_status processContext(polyglue_token& context);
    polyglue_status setService(const ServiceKey& key, polyglue_token provider);
    polyglue_status clearService(const ServiceKey& key);
    polyglue_status getService(const ServiceKey& key, polyglue_token& owner);
    polyglue_status containsService(const ServiceKey& key, std::uint8_t& present);
    polyglue_status notifyService(const ServiceKey& key);
    polyglue_status observeService(polyglue_token scope, const ServiceKey& key, polyglue_notification& notification, polyglue_token& observation);
    polyglue_status closeObservation(polyglue_token observation);

   private:
    static constexpr auto ticketKindBits = 5;
    static constexpr auto ticketKindMask = (std::uint64_t{1} << ticketKindBits) - 1;

    static std::array<std::uint64_t, 2> newOrigin();

    Runtime();

    polyglue_status check(polyglue_token token, TicketKind kind) const;
    polyglue_status findContext(polyglue_token control, std::shared_ptr<Context>& context) const;
    polyglue_status findAdmission(polyglue_token scope, std::shared_ptr<Context>& context) const;
    polyglue_status findAttachment(polyglue_token token, std::shared_ptr<Attachment>& attachment) const;
    polyglue_status findStreamLocked(polyglue_token token, TicketKind kind, std::shared_ptr<Stream>& stream) const;
    polyglue_status findDataLocked(polyglue_token owner, DataTicket& ticket) const;
    polyglue_status findProvider(polyglue_token token, TicketKind kind, std::shared_ptr<Provider>& provider) const;
    polyglue_status findCallable(polyglue_token token, std::shared_ptr<Provider>& provider) const;
    polyglue_status findScope(polyglue_token scope, std::shared_ptr<Context>& context, std::shared_ptr<Attachment>& attachment) const;
    polyglue_status findService(polyglue_token token, ServiceTicket& ticket) const;
    polyglue_status openProcessContext();
    bool isProcessContext(std::uint64_t context) const noexcept;
    void signal(std::vector<std::shared_ptr<ServiceObserver>>& observers);
    polyglue_status admit(polyglue_token owner, const std::shared_ptr<Provider>& provider, polyglue_contract_id contract, std::uint32_t tableSize, polyglue_provider_call& call);
    polyglue_status findAsync(polyglue_token token, TicketKind kind, std::shared_ptr<AsyncOperation>& operation) const;
    polyglue_status findCancellation(polyglue_token token, TicketKind kind, const CancellationTicket*& ticket) const;
    polyglue_status findValue(polyglue_token owner, std::shared_ptr<ValueBuffer>& value) const;
    void dispatchCancellation(CancellationObserver& observer);
    polyglue_status findAsyncBinding(polyglue_token control, polyglue_token owner, polyglue_contract_id contract, std::uint32_t tableSize, std::shared_ptr<Context>& context, std::shared_ptr<Provider>& provider) const;
    static polyglue_status validateContract(const Provider& provider, polyglue_contract_id contract, std::uint32_t tableSize);
    static polyglue_status selectView(const Provider& provider, polyglue_contract_id contract, std::uint32_t tableSize, const polyglue_abi_header*& table);
    void discardUnclaimed(AsyncOperation& operation, AsyncPayload& discarded);
    polyglue_token issue(std::uint64_t context, TicketKind kind);

    const std::array<std::uint64_t, 2> storedOrigin;
    std::mutex storedMutex;
    std::uint64_t serial = 0;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> contexts;
    std::unordered_map<std::uint64_t, Ticket> storedTickets;
    std::unordered_map<std::uint64_t, AsyncTicket> asyncTickets;
    std::unordered_map<std::uint64_t, CancellationTicket> cancellationTickets;
    std::unordered_map<std::uint64_t, ValueTicket> valueTickets;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> storedReferences;
    std::unordered_map<std::uint64_t, std::shared_ptr<Attachment>> attachments;
    std::unordered_map<std::uint64_t, std::pair<TicketKind, std::shared_ptr<Stream>>> streams;
    std::unordered_map<std::uint64_t, DataTicket> storedData;
    std::unordered_map<std::uint64_t, ServiceTicket> serviceTickets;
    std::unordered_map<std::uint64_t, std::shared_ptr<ServiceObserver>> observationTickets;
    ServiceSlots services;
    polyglue_token processControl{};
};

}  // namespace polyglue

#endif
