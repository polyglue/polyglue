#ifndef POLYGLUE_ASYNC_OPERATION_HPP
#define POLYGLUE_ASYNC_OPERATION_HPP

#include <memory>
#include <optional>
#include <polyglue/status.hpp>
#include <polyglue/token.hpp>

#include "async-phase.hpp"
#include "async-work.hpp"
#include "cancellation-state.hpp"
#include "context.hpp"
#include "correlation-ids.hpp"
#include "notification.hpp"

namespace polyglue {

class AsyncOperation : public std::enable_shared_from_this<AsyncOperation> {
   public:
    AsyncOperation(std::shared_ptr<Context> context, abi::ContractId contract) noexcept;
    ~AsyncOperation();

    AsyncOperation(const AsyncOperation&) = delete;
    AsyncOperation& operator=(const AsyncOperation&) = delete;

    void track() noexcept;
    void untrack() noexcept;
    void settle(Status status) noexcept;
    void end() noexcept;
    void detach() noexcept;
    bool preparedFor(const Attachment& host) const noexcept;
    AsyncOperation* next() const noexcept;
    bool stop_requested() const noexcept;

    const std::shared_ptr<Context> context;
    const std::uint64_t correlation = CorrelationIds::next();
    const abi::ContractId contract;
    std::shared_ptr<AsyncWork> work;
    std::shared_ptr<CancellationState> cancellation;
    std::shared_ptr<CancellationObserver> cancellationObserver;
    AsyncPayload payload;
    Notification notification;
    Notification stopNotification;
    AsyncPhase phase = AsyncPhase::prepared;
    // The status that a start of a revoked operation returns.
    Status refusal = Status::ClosedContext;
    std::optional<Status> canonical;
    std::optional<Status> terminal;
    detail::Token delivery{};
    bool executionEnded = false;
    bool claimed = false;
    bool counted = false;
    bool watched = false;

   private:
    void conclude() noexcept;

    AsyncOperation** link = nullptr;
    AsyncOperation* storedNext = nullptr;
};

}  // namespace polyglue

#endif
