#ifndef POLYGLUE_RUNTIME_HPP
#define POLYGLUE_RUNTIME_HPP

#include <polyglue/async.h>

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "async-ticket.hpp"
#include "context.hpp"
#include "ticket-kind.hpp"
#include "ticket.hpp"

namespace polyglue {

class Runtime {
   public:
    static Runtime& instance();

    pg_status open(pg_token& control);
    pg_status close(pg_token control);
    pg_status release_context(pg_token control);
    pg_status create(pg_token control, const pg_provider_descriptor& descriptor, pg_token& owner);
    pg_status retain(pg_token owner, pg_token& retained);
    pg_status enter(pg_token owner, pg_contract_id contract, std::uint32_t table_size, pg_provider_call& call);
    pg_status retire(pg_token ticket, TicketKind kind);

    pg_status validate_async_binding(pg_token control, pg_token provider, pg_contract_id contract, std::uint32_t table_size);
    pg_status prepare(pg_token control, pg_token provider, pg_contract_id contract, std::uint32_t table_size, pg_contract_id operation_contract, pg_async_entry entry, pg_async_payload& arguments, pg_token& prepared);
    pg_status start(pg_token prepared, pg_token& operation);
    pg_status async_release(pg_token token, TicketKind kind);
    pg_status cancel(pg_token operation);
    pg_status observe(pg_token operation, pg_status& terminal);
    pg_status watch(pg_token operation, pg_async_notification& notification);
    pg_status complete(pg_token completion, pg_contract_id operation_contract, pg_status status, pg_async_payload& payload);
    pg_status retain_completion(pg_token completion, pg_token& retained);
    pg_status execution_cancelled(pg_token execution, std::uint8_t& cancelled);
    pg_status execution_end(pg_token execution);
    pg_status claim_delivery(pg_token operation, pg_contract_id operation_contract, pg_async_delivery& delivery);
    pg_status commit_delivery(pg_token delivery, pg_status materialized);

   private:
    Runtime();

    pg_status check(pg_token token, TicketKind kind) const;
    pg_status find_context(pg_token control, std::shared_ptr<Context>& context) const;
    pg_status find_provider(pg_token token, TicketKind kind, std::shared_ptr<Provider>& provider) const;
    pg_status find_async(pg_token token, TicketKind kind, std::shared_ptr<AsyncOperation>& operation) const;
    pg_status find_async_binding(pg_token control, pg_token owner, pg_contract_id contract, std::uint32_t table_size, std::shared_ptr<Context>& context, std::shared_ptr<Provider>& provider) const;
    static pg_status validate_contract(const Provider& provider, pg_contract_id contract, std::uint32_t table_size);
    void discard_unclaimed(AsyncOperation& operation, AsyncPayload& discarded);
    pg_token issue(std::uint64_t context, TicketKind kind);

    const std::array<std::uint64_t, 2> origin_;
    std::mutex mutex_;
    std::uint64_t serial_ = 0;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> contexts_;
    std::unordered_map<std::uint64_t, Ticket> tickets_;
    std::unordered_map<std::uint64_t, AsyncTicket> async_tickets_;
};

}  // namespace polyglue

#endif
