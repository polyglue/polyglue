#ifndef POLYGLUE_RUNTIME_HPP
#define POLYGLUE_RUNTIME_HPP

#include <polyglue/async.h>
#include <polyglue/value.h>

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "async-ticket.hpp"
#include "attachment.hpp"
#include "cancellation-ticket.hpp"
#include "context.hpp"
#include "data-storage.hpp"
#include "stream.hpp"
#include "ticket-kind.hpp"
#include "ticket.hpp"
#include "value-capture.hpp"
#include "value-ticket.hpp"

namespace polyglue {

class Runtime {
   public:
    static Runtime& instance();

    pg_status open(pg_token& control);
    pg_status close(pg_token control);
    pg_status release_context(pg_token control);
    pg_status create(pg_token scope, const pg_provider_descriptor& descriptor, pg_token& owner);
    pg_status reference_context(pg_token ticket, pg_token& reference);
    pg_status release_reference(pg_token reference);
    pg_status create_stream(pg_token scope, std::uint32_t capacity, pg_token& producer, pg_token& source);
    pg_status subscribe_stream(pg_token source, pg_token& subscription);
    pg_status find_stream(pg_token token, TicketKind kind, std::shared_ptr<Stream>& stream);
    pg_status release_stream(pg_token ticket);
    pg_status create_data(pg_token scope, std::shared_ptr<DataStorage> storage, pg_token& owner);
    pg_status derive_data(pg_token owner, std::uint64_t offset, std::uint64_t length, bool whole, pg_token& derived);
    pg_status find_data(pg_token owner, DataTicket& ticket);
    pg_status begin_data_access(pg_token owner, bool write, DataTicket& ticket);
    void end_data_access(const DataTicket& ticket, bool write);
    pg_status release_data(pg_token owner);
    pg_status admit_data(pg_token scope, std::shared_ptr<Context>& context);
    pg_status attach(pg_token scope, const pg_executor& owner, pg_token& attachment);
    pg_status bind_executor(pg_token attachment, const std::string& name, const pg_executor& executor);
    pg_status resolve_executor(pg_token attachment, const std::string& name, std::shared_ptr<ExecutorBinding>& executor);
    pg_status close_attachment(pg_token attachment);
    pg_status await_attachment(pg_token attachment, std::uint64_t timeout_milliseconds);
    pg_status release_attachment(pg_token attachment);
    pg_status await_context(pg_token control, std::uint64_t timeout_milliseconds);
    pg_status retain(pg_token owner, pg_token& retained);
    pg_status lease(pg_token owner, std::uint32_t flags, pg_token& lease);
    pg_status enter(pg_token owner, pg_contract_id contract, std::uint32_t table_size, pg_provider_call& call);
    pg_status supports(pg_token owner, pg_contract_id contract, std::uint32_t table_size);
    pg_status retire(pg_token ticket, TicketKind kind);

    pg_status validate_async_binding(pg_token control, pg_token provider, pg_contract_id contract, std::uint32_t table_size);
    pg_status prepare(pg_token control, pg_token provider, pg_contract_id contract, std::uint32_t table_size, pg_contract_id operation_contract, pg_async_entry entry, pg_async_payload& arguments, pg_token& prepared);
    pg_status start(pg_token prepared, const pg_token* cancellation, pg_token& operation);
    pg_status async_release(pg_token token, TicketKind kind);
    pg_status cancel(pg_token operation);
    pg_status observe(pg_token operation, pg_status& terminal);
    pg_status watch(pg_token operation, pg_notification& notification);
    pg_status complete(pg_token completion, pg_contract_id operation_contract, pg_status status, pg_async_payload& payload);
    pg_status retain_completion(pg_token completion, pg_token& retained);
    pg_status execution_cancelled(pg_token execution, std::uint8_t& cancelled);
    pg_status execution_end(pg_token execution);
    pg_status claim_delivery(pg_token operation, pg_contract_id operation_contract, pg_async_delivery& delivery);
    pg_status commit_delivery(pg_token delivery, pg_status materialized);
    pg_status create_cancellation(pg_token control, pg_token& source);
    pg_status retain_cancellation(pg_token owner, TicketKind kind, pg_token& token);
    pg_status request_cancellation(pg_token source);
    pg_status cancellation_requested(pg_token token, std::uint8_t& requested);
    pg_status subscribe_cancellation(pg_token token, pg_notification& notification, pg_token& observer);
    pg_status release_cancellation(pg_token token, TicketKind kind);
    pg_status capture_value(pg_token scope, pg_value_kind kind, std::uint64_t size, ValueCapture capture, const void* input, pg_token& owner);
    pg_status read_value(pg_token owner, pg_value_kind kind, pg_value_reader reader, void* cookie);
    pg_status release_value(pg_token owner);

   private:
    Runtime();

    pg_status check(pg_token token, TicketKind kind) const;
    pg_status find_context(pg_token control, std::shared_ptr<Context>& context) const;
    pg_status find_admission(pg_token scope, std::shared_ptr<Context>& context) const;
    pg_status find_attachment(pg_token token, std::shared_ptr<Attachment>& attachment) const;
    pg_status find_stream_locked(pg_token token, TicketKind kind, std::shared_ptr<Stream>& stream) const;
    pg_status find_data_locked(pg_token owner, DataTicket& ticket) const;
    pg_status find_provider(pg_token token, TicketKind kind, std::shared_ptr<Provider>& provider) const;
    pg_status find_async(pg_token token, TicketKind kind, std::shared_ptr<AsyncOperation>& operation) const;
    pg_status find_cancellation(pg_token token, TicketKind kind, const CancellationTicket*& ticket) const;
    pg_status find_value(pg_token owner, std::shared_ptr<ValueBuffer>& value) const;
    void dispatch_cancellation(CancellationObserver& observer);
    pg_status find_async_binding(pg_token control, pg_token owner, pg_contract_id contract, std::uint32_t table_size, std::shared_ptr<Context>& context, std::shared_ptr<Provider>& provider) const;
    static pg_status validate_contract(const Provider& provider, pg_contract_id contract, std::uint32_t table_size);
    static pg_status select_view(const Provider& provider, pg_contract_id contract, std::uint32_t table_size, const pg_abi_header*& table);
    void discard_unclaimed(AsyncOperation& operation, AsyncPayload& discarded);
    pg_token issue(std::uint64_t context, TicketKind kind);

    const std::array<std::uint64_t, 2> origin_;
    std::mutex mutex_;
    std::uint64_t serial_ = 0;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> contexts_;
    std::unordered_map<std::uint64_t, Ticket> tickets_;
    std::unordered_map<std::uint64_t, AsyncTicket> async_tickets_;
    std::unordered_map<std::uint64_t, CancellationTicket> cancellation_tickets_;
    std::unordered_map<std::uint64_t, ValueTicket> value_tickets_;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> references_;
    std::unordered_map<std::uint64_t, std::shared_ptr<Attachment>> attachments_;
    std::unordered_map<std::uint64_t, std::pair<TicketKind, std::shared_ptr<Stream>>> streams_;
    std::unordered_map<std::uint64_t, DataTicket> data_;
};

}  // namespace polyglue

#endif
