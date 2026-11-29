#ifndef POLYGLUE_RUNTIME_HPP
#define POLYGLUE_RUNTIME_HPP

#include <polyglue/abi.h>

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>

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

   private:
    Runtime();

    pg_status check(pg_token token, TicketKind kind) const;
    pg_status find_context(pg_token control, std::shared_ptr<Context>& context) const;
    pg_status find_provider(pg_token token, TicketKind kind, std::shared_ptr<Provider>& provider) const;
    pg_token issue(std::uint64_t context, TicketKind kind);

    const std::array<std::uint64_t, 2> origin_;
    std::mutex mutex_;
    std::uint64_t serial_ = 0;
    std::unordered_map<std::uint64_t, std::shared_ptr<Context>> contexts_;
    std::unordered_map<std::uint64_t, Ticket> tickets_;
};

}  // namespace polyglue

#endif
