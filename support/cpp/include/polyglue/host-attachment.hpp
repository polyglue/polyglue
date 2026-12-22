#ifndef POLYGLUE_HOST_ATTACHMENT_HPP
#define POLYGLUE_HOST_ATTACHMENT_HPP

#include <polyglue/abi.h>
#include <polyglue/executor.h>
#include <polyglue/service.h>

#include <cstdint>
#include <mutex>
#include <polyglue/status.hpp>

namespace polyglue::detail {

// The attachment of one host domain in the process runtime, such as the JVM. The first use opens it. Closing it clears the services the host set, closes its observations and waits for native code to release the host's objects. A use after that opens a new attachment, so nothing of the closed one is reached again.
class HostAttachment {
   public:
    using Affinity = std::uint8_t(POLYGLUE_CALL*)(void* host);

    // The affinity asks the host itself whether the calling thread belongs to it.
    explicit HostAttachment(Affinity affinity) noexcept : storedAffinity(affinity) {}

    HostAttachment(const HostAttachment&) = delete;
    HostAttachment& operator=(const HostAttachment&) = delete;

    // The scope new providers and observations of the host are bound in. While a close is pending the scope refuses them with ClosedAttachment.
    Status scope(void* host, abi::Token& output) noexcept {
        const std::lock_guard lock(storedMutex);

        if (storedScope.ticket == 0) {
            const auto opened = open(host);

            if (opened != Status::Ok) {
                return opened;
            }
        }

        output = storedScope;
        return Status::Ok;
    }

    // Answers DrainPending when native code still holds an object of the host at the time limit. The attachment stays closing, and a later call goes on waiting.
    Status close(std::uint64_t timeoutMilliseconds) noexcept {
        const auto closing = current();

        if (closing.ticket == 0) {
            return Status::Ok;
        }

        auto status = static_cast<Status>(polyglue_attachment_close(closing, nullptr));

        if (status == Status::DrainPending) {
            status = static_cast<Status>(polyglue_attachment_await_closed(closing, timeoutMilliseconds, nullptr));
        }

        const std::lock_guard lock(storedMutex);

        // Another thread that closed the same attachment may have released it first.
        if (storedScope.ticket != closing.ticket) {
            return Status::Ok;
        }

        if (status != Status::Ok) {
            return status;
        }

        const auto released = static_cast<Status>(polyglue_attachment_release(closing, nullptr));

        if (released == Status::Ok) {
            storedScope = {};
        }

        return released;
    }

   private:
    abi::Token current() noexcept {
        const std::lock_guard lock(storedMutex);
        return storedScope;
    }

    Status open(void* host) noexcept {
        abi::Token context{};
        const auto status = static_cast<Status>(polyglue_runtime_context(&context, nullptr));

        if (status != Status::Ok) {
            return status;
        }

        const abi::Executor executor{{abi::abiVersion, sizeof(abi::Executor)}, host, storedAffinity, submit, nullptr};
        return static_cast<Status>(polyglue_context_attach(context, &executor, abi::entryAnyThread, &storedScope, nullptr));
    }

    // Native code calls the host's objects on its own thread, so nothing is queued on the host.
    static abi::Status POLYGLUE_CALL submit(void*, abi::Task) noexcept {
        return Status::SchedulerRejected;
    }

    const Affinity storedAffinity;
    std::mutex storedMutex;
    abi::Token storedScope{};
};

}  // namespace polyglue::detail

#endif
