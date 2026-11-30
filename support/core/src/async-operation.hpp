#ifndef POLYGLUE_ASYNC_OPERATION_HPP
#define POLYGLUE_ASYNC_OPERATION_HPP

#include <memory>
#include <optional>

#include "async-phase.hpp"
#include "async-work.hpp"
#include "cancellation-state.hpp"
#include "context.hpp"
#include "notification.hpp"

namespace polyglue {

class AsyncOperation : public std::enable_shared_from_this<AsyncOperation> {
   public:
    AsyncOperation(std::shared_ptr<Context> context, polyglue_contract_id contract) noexcept;
    ~AsyncOperation();

    AsyncOperation(const AsyncOperation&) = delete;
    AsyncOperation& operator=(const AsyncOperation&) = delete;

    void track() noexcept;
    void untrack() noexcept;
    void settle(polyglue_status status) noexcept;
    bool stop_requested() const noexcept;

    const std::shared_ptr<Context> context;
    const polyglue_contract_id contract;
    std::shared_ptr<AsyncWork> work;
    std::shared_ptr<CancellationState> cancellation;
    std::shared_ptr<CancellationObserver> cancellation_observer;
    AsyncPayload payload;
    Notification notification;
    AsyncPhase phase = AsyncPhase::prepared;
    std::optional<polyglue_status> canonical;
    std::optional<polyglue_status> terminal;
    polyglue_token delivery{};
    bool execution_ended = false;
    bool claimed = false;
    bool watched = false;

   private:
    AsyncOperation** link = nullptr;
    AsyncOperation* stored_next = nullptr;
};

}  // namespace polyglue

#endif
