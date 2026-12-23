#ifndef POLYGLUE_ABI_BOUNDARY_HPP
#define POLYGLUE_ABI_BOUNDARY_HPP

#include <polyglue/async.h>
#include <polyglue/executor.h>
#include <polyglue/notification.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <polyglue/status.hpp>
#include <string>

#include "abi-argument.hpp"
#include "runtime.hpp"

namespace polyglue {

// The checks and conversions every C ABI entry point applies to its untrusted arguments before it reaches the runtime.
class AbiBoundary {
   public:
    template <typename T>
    static bool aligned(const T* pointer) noexcept {
        return pointer != nullptr && reinterpret_cast<std::uintptr_t>(pointer) % alignof(T) == 0;
    }

    static bool emptyToken(const abi::Token& token) noexcept {
        return token.origin[0] == 0 && token.origin[1] == 0 && token.context == 0 && token.ticket == 0;
    }

    static bool emptyTokenOutput(const abi::Token* output) noexcept {
        return aligned(output) && emptyToken(*output);
    }

    static bool validNotification(const abi::Notification* notification) noexcept {
        return aligned(notification) && notification->data != nullptr && notification->notify != nullptr && notification->destroy != nullptr;
    }

    static bool validPayload(const abi::AsyncPayload* payload) noexcept {
        return aligned(payload) && ((payload->data == nullptr) == (payload->destroy == nullptr)) && ((payload->data == nullptr) == (payload->size == 0));
    }

    static bool overlaps(const void* left, std::size_t leftSize, const void* right, std::size_t rightSize) noexcept {
        const auto leftAddress = reinterpret_cast<std::uintptr_t>(left);
        const auto rightAddress = reinterpret_cast<std::uintptr_t>(right);

        if (leftAddress <= rightAddress) {
            return rightAddress - leftAddress < leftSize;
        }

        return leftAddress - rightAddress < rightSize;
    }

    static Status validExecutor(const abi::Executor* executor) noexcept {
        if (!aligned(executor) || executor->header.structSize != sizeof(*executor) || executor->isCurrent == nullptr || executor->submit == nullptr) {
            return Status::InvalidDescriptor;
        }

        return executor->header.abiVersion == abi::abiVersion ? Status::Ok : Status::IncompatibleAbi;
    }

    // Absent options leave every counter unbounded. A set limit is a positive count, so a zero maximum, a flag other than zero or one or reserved bits is a malformed descriptor.
    static Status contextCounts(const abi::ContextCounts* counts) noexcept {
        if (counts == nullptr || !aligned(counts)) {
            return Status::InvalidArgument;
        }

        if (counts->header.structSize != sizeof(*counts)) {
            return Status::InvalidDescriptor;
        }

        return counts->header.abiVersion == abi::abiVersion ? Status::Ok : Status::IncompatibleAbi;
    }

    static Status contextLimits(const abi::ContextOptions* options, ContextLimits& limits, bool& tracing) noexcept {
        if (options == nullptr) {
            return Status::Ok;
        }

        if (!aligned(options) || options->header.structSize != sizeof(*options)) {
            return Status::InvalidDescriptor;
        }

        if (options->header.abiVersion != abi::abiVersion) {
            return Status::IncompatibleAbi;
        }

        if (options->traceEnabled > 1 || options->reserved != 0) {
            return Status::InvalidDescriptor;
        }

        const std::array<const abi::Limit*, ContextLimits::counters> counters{&options->providers, &options->operations, &options->cancellations, &options->values, &options->references, &options->attachments, &options->streams, &options->data};
        const std::array<const abi::Limit*, ContextLimits::budgets> budgets{&options->ownedBytes, &options->temporaryBytes, &options->accessLeases, &options->attachmentRoots, &options->attachmentQueuedBytes, &options->streamQueuedBytes};

        if (!readLimits<ContextCounter>(counters, limits) || !readLimits<ContextBudget>(budgets, limits)) {
            return Status::InvalidDescriptor;
        }

        tracing = options->traceEnabled == 1;
        return Status::Ok;
    }

    template <typename Kind, std::size_t Count>
    static bool readLimits(const std::array<const abi::Limit*, Count>& entries, ContextLimits& limits) noexcept {
        for (std::size_t index = 0; index < Count; ++index) {
            const auto& entry = *entries[index];

            if (entry.isSet > 1 || entry.reserved != 0 || (entry.isSet == 1 && entry.maximum == 0)) {
                return false;
            }

            if (entry.isSet == 1) {
                limits.set(static_cast<Kind>(index), entry.maximum);
            }
        }

        return true;
    }

    // Executor names are short lowercase identifiers, and the owner executor is always bound at attach.
    static Status executorName(abi::BytesView name, std::string& key) noexcept {
        if (name.data == nullptr || name.size == 0 || name.size > abi::maxExecutorNameBytes) {
            return Status::InvalidArgument;
        }

        for (uint64_t index = 0; index < name.size; ++index) {
            const auto byte = name.data[index];
            const auto lower = byte >= 'a' && byte <= 'z';
            const auto tail = byte == '_' || byte == '-' || (byte >= '0' && byte <= '9');

            if (!lower && (index == 0 || !tail)) {
                return Status::InvalidArgument;
            }
        }

        try {
            key.assign(reinterpret_cast<const char*>(name.data), static_cast<std::size_t>(name.size));
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        }

        return Status::Ok;
    }

    template <typename Action, typename... Args>
    static Status callRuntime(Action action, Args&&... args) noexcept {
        try {
            return (Runtime::instance().*action)(AbiArgument::forward(static_cast<Args&&>(args))...);
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        } catch (...) {
            return Status::InternalError;
        }
    }

    template <typename Operation>
    static Status withStream(abi::Token token, TicketKind kind, Operation operation) noexcept {
        std::shared_ptr<Stream> stream;
        const auto status = callRuntime(&Runtime::findStream, token, kind, stream);

        if (status != Status::Ok) {
            return status;
        }

        try {
            return operation(*stream);
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        } catch (...) {
            return Status::InternalError;
        }
    }
};

}  // namespace polyglue

#endif
