#ifndef POLYGLUE_RUNTIME_HPP
#define POLYGLUE_RUNTIME_HPP

#include <polyglue/async.h>
#include <polyglue/value.h>

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

#include "async-ticket.hpp"
#include "attachment.hpp"
#include "cancellation-ticket.hpp"
#include "context.hpp"
#include "data-storage.hpp"
#include "default-selection.hpp"
#include "registration-ticket.hpp"
#include "registry-ticket.hpp"
#include "service-key.hpp"
#include "service-table.hpp"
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
    polyglue_status release_context(polyglue_token control);
    polyglue_status create(polyglue_token scope, const polyglue_provider_descriptor& descriptor, polyglue_token& owner);
    polyglue_status reference_context(polyglue_token ticket, polyglue_token& reference);
    polyglue_status release_reference(polyglue_token reference);
    polyglue_status create_stream(polyglue_token scope, std::uint32_t capacity, polyglue_token& producer, polyglue_token& source);
    polyglue_status subscribe_stream(polyglue_token source, polyglue_token& subscription);
    polyglue_status find_stream(polyglue_token token, TicketKind kind, std::shared_ptr<Stream>& stream);
    polyglue_status release_stream(polyglue_token ticket);
    polyglue_status create_data(polyglue_token scope, std::shared_ptr<DataStorage> storage, polyglue_token& owner);
    polyglue_status derive_data(polyglue_token owner, std::uint64_t offset, std::uint64_t length, bool whole, polyglue_token& derived);
    polyglue_status find_data(polyglue_token owner, DataTicket& ticket);
    polyglue_status begin_data_access(polyglue_token owner, bool write, DataTicket& ticket);
    void end_data_access(const DataTicket& ticket, bool write);
    polyglue_status release_data(polyglue_token owner);
    polyglue_status admit_data(polyglue_token scope, std::shared_ptr<Context>& context);
    polyglue_status attach(polyglue_token scope, const polyglue_executor& owner, polyglue_token& attachment);
    polyglue_status bind_executor(polyglue_token attachment, const std::string& name, const polyglue_executor& executor);
    polyglue_status resolve_executor(polyglue_token attachment, const std::string& name, std::shared_ptr<ExecutorBinding>& executor);
    polyglue_status close_attachment(polyglue_token attachment);
    polyglue_status await_attachment(polyglue_token attachment, std::uint64_t timeout_milliseconds);
    polyglue_status release_attachment(polyglue_token attachment);
    polyglue_status await_context(polyglue_token control, std::uint64_t timeout_milliseconds);
    polyglue_status retain(polyglue_token owner, polyglue_token& retained);
    polyglue_status lease(polyglue_token owner, std::uint32_t flags, polyglue_token& lease);
    polyglue_status enter(polyglue_token owner, polyglue_contract_id contract, std::uint32_t table_size, polyglue_provider_call& call);
    polyglue_status supports(polyglue_token owner, polyglue_contract_id contract, std::uint32_t table_size);
    polyglue_status retire(polyglue_token ticket, TicketKind kind);

    polyglue_status validate_async_binding(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t table_size);
    polyglue_status prepare(polyglue_token control, polyglue_token provider, polyglue_contract_id contract, std::uint32_t table_size, polyglue_contract_id operation_contract, polyglue_async_entry entry, polyglue_async_payload& arguments, polyglue_token& prepared);
    polyglue_status start(polyglue_token prepared, const polyglue_token* cancellation, polyglue_token& operation);
    polyglue_status async_release(polyglue_token token, TicketKind kind);
    polyglue_status cancel(polyglue_token operation);
    polyglue_status observe(polyglue_token operation, polyglue_status& terminal);
    polyglue_status watch(polyglue_token operation, polyglue_notification& notification);
    polyglue_status complete(polyglue_token completion, polyglue_contract_id operation_contract, polyglue_status status, polyglue_async_payload& payload);
    polyglue_status retain_completion(polyglue_token completion, polyglue_token& retained);
    polyglue_status execution_cancelled(polyglue_token execution, std::uint8_t& cancelled);
    polyglue_status execution_end(polyglue_token execution);
    polyglue_status claim_delivery(polyglue_token operation, polyglue_contract_id operation_contract, polyglue_async_delivery& delivery);
    polyglue_status commit_delivery(polyglue_token delivery, polyglue_status materialized);
    polyglue_status create_cancellation(polyglue_token control, polyglue_token& source);
    polyglue_status retain_cancellation(polyglue_token owner, TicketKind kind, polyglue_token& token);
    polyglue_status request_cancellation(polyglue_token source);
    polyglue_status cancellation_requested(polyglue_token token, std::uint8_t& requested);
    polyglue_status subscribe_cancellation(polyglue_token token, polyglue_notification& notification, polyglue_token& observer);
    polyglue_status release_cancellation(polyglue_token token, TicketKind kind);
    polyglue_status capture_value(polyglue_token scope, polyglue_value_kind kind, std::uint64_t size, ValueCapture capture, const void* input, polyglue_token& owner);
    polyglue_status read_value(polyglue_token owner, polyglue_value_kind kind, polyglue_value_reader reader, void* cookie);
    polyglue_status release_value(polyglue_token owner);

    polyglue_status select_default(polyglue_token scope, polyglue_token& selection);
    polyglue_status clear_default(polyglue_token selection);
    polyglue_status global_registry(polyglue_token& registry);
    polyglue_status default_registry(polyglue_token scope, polyglue_token& registry);
    polyglue_status create_registry(polyglue_token scope, polyglue_token& registry);
    polyglue_status close_registry(polyglue_token registry);
    polyglue_status release_registry(polyglue_token registry);
    polyglue_status register_service(polyglue_token registry, const ServiceKey& key, polyglue_token provider, std::uint32_t policy, polyglue_token& registration);
    polyglue_status unregister_service(polyglue_token registration);
    polyglue_status release_registration(polyglue_token registration);
    polyglue_status get_service(polyglue_token registry, const ServiceKey& key, std::uint32_t mode, polyglue_token& owner);
    polyglue_status contains_service(polyglue_token registry, const ServiceKey& key, std::uint8_t& present);

   private:
    Runtime();

    polyglue_status check(polyglue_token token, TicketKind kind) const;
    polyglue_status find_context(polyglue_token control, std::shared_ptr<Context>& context) const;
    polyglue_status find_admission(polyglue_token scope, std::shared_ptr<Context>& context) const;
    polyglue_status find_attachment(polyglue_token token, std::shared_ptr<Attachment>& attachment) const;
    polyglue_status find_stream_locked(polyglue_token token, TicketKind kind, std::shared_ptr<Stream>& stream) const;
    polyglue_status find_data_locked(polyglue_token owner, DataTicket& ticket) const;
    polyglue_status find_provider(polyglue_token token, TicketKind kind, std::shared_ptr<Provider>& provider) const;
    polyglue_status find_callable(polyglue_token token, std::shared_ptr<Provider>& provider) const;
    polyglue_status find_scope(polyglue_token scope, std::shared_ptr<Context>& context, std::shared_ptr<Attachment>& attachment) const;
    polyglue_status find_registry(polyglue_token token, RegistryTicket& ticket) const;
    polyglue_status find_registration(polyglue_token token, RegistrationTicket& ticket) const;
    polyglue_status find_service(polyglue_token token, ServiceTicket& ticket) const;
    polyglue_status admit(polyglue_token owner, const std::shared_ptr<Provider>& provider, polyglue_contract_id contract, std::uint32_t table_size, polyglue_provider_call& call);
    polyglue_status issue_registry(std::uint64_t context, std::shared_ptr<ServiceTable> registry, std::shared_ptr<Attachment> owner, polyglue_token& handle);
    std::shared_ptr<ServiceTable> primary_registry(std::uint64_t context);
    void remove_registrations(std::uint64_t context, const Attachment& attachment, std::vector<std::shared_ptr<Provider>>& displaced);
    void close_registries(std::uint64_t context, std::vector<std::shared_ptr<Provider>>& displaced);
    polyglue_status find_async(polyglue_token token, TicketKind kind, std::shared_ptr<AsyncOperation>& operation) const;
    polyglue_status find_cancellation(polyglue_token token, TicketKind kind, const CancellationTicket*& ticket) const;
    polyglue_status find_value(polyglue_token owner, std::shared_ptr<ValueBuffer>& value) const;
    void dispatch_cancellation(CancellationObserver& observer);
    polyglue_status find_async_binding(polyglue_token control, polyglue_token owner, polyglue_contract_id contract, std::uint32_t table_size, std::shared_ptr<Context>& context, std::shared_ptr<Provider>& provider) const;
    static polyglue_status validate_contract(const Provider& provider, polyglue_contract_id contract, std::uint32_t table_size);
    static polyglue_status select_view(const Provider& provider, polyglue_contract_id contract, std::uint32_t table_size, const polyglue_abi_header*& table);
    void discard_unclaimed(AsyncOperation& operation, AsyncPayload& discarded);
    polyglue_token issue(std::uint64_t context, TicketKind kind);

    const std::array<std::uint64_t, 2> stored_origin;
    std::mutex stored_mutex;
    std::uint64_t serial = 0;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> contexts;
    std::unordered_map<std::uint64_t, Ticket> stored_tickets;
    std::unordered_map<std::uint64_t, AsyncTicket> async_tickets;
    std::unordered_map<std::uint64_t, CancellationTicket> cancellation_tickets;
    std::unordered_map<std::uint64_t, ValueTicket> value_tickets;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> stored_references;
    std::unordered_map<std::uint64_t, std::shared_ptr<Attachment>> attachments;
    std::unordered_map<std::uint64_t, std::pair<TicketKind, std::shared_ptr<Stream>>> streams;
    std::unordered_map<std::uint64_t, DataTicket> stored_data;
    std::unordered_map<std::uint64_t, std::vector<std::shared_ptr<ServiceTable>>> registries;
    std::unordered_map<std::uint64_t, RegistryTicket> registry_tickets;
    std::unordered_map<std::uint64_t, RegistrationTicket> registration_tickets;
    std::unordered_map<std::uint64_t, ServiceTicket> service_tickets;
    std::optional<DefaultSelection> selected;
};

}  // namespace polyglue

#endif
