#ifndef POLYGLUE_ASYNC_OPERATION_HPP
#define POLYGLUE_ASYNC_OPERATION_HPP

#include <memory>
#include <optional>

#include "async-notification.hpp"
#include "async-phase.hpp"
#include "async-work.hpp"
#include "context.hpp"

namespace polyglue {

class AsyncOperation : public std::enable_shared_from_this<AsyncOperation> {
   public:
    AsyncOperation(std::shared_ptr<Context> context, pg_contract_id contract) noexcept;
    ~AsyncOperation();

    AsyncOperation(const AsyncOperation&) = delete;
    AsyncOperation& operator=(const AsyncOperation&) = delete;

    void track() noexcept;
    void untrack() noexcept;
    void settle(pg_status status) noexcept;

    const std::shared_ptr<Context> context;
    const pg_contract_id contract;
    std::shared_ptr<AsyncWork> work;
    AsyncPayload payload;
    AsyncNotification notification;
    AsyncPhase phase = AsyncPhase::prepared;
    std::optional<pg_status> canonical;
    std::optional<pg_status> terminal;
    pg_token delivery{};
    bool execution_ended = false;
    bool claimed = false;
    bool watched = false;

   private:
    AsyncOperation** link_ = nullptr;
    AsyncOperation* next_ = nullptr;
};

}  // namespace polyglue

#endif
