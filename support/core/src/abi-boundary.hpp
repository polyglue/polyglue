#ifndef POLYGLUE_ABI_BOUNDARY_HPP
#define POLYGLUE_ABI_BOUNDARY_HPP

#include <polyglue/async.h>
#include <polyglue/executor.h>
#include <polyglue/notification.h>
#include <polyglue/status-code.hpp>

#include <cstddef>
#include <cstdint>
#include <new>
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

    static bool emptyToken(const polyglue_token& token) noexcept {
        return token.origin[0] == 0 && token.origin[1] == 0 && token.context == 0 && token.ticket == 0;
    }

    static bool emptyTokenOutput(const polyglue_token* output) noexcept {
        return aligned(output) && emptyToken(*output);
    }

    static bool validNotification(const polyglue_notification* notification) noexcept {
        return aligned(notification) && notification->data != nullptr && notification->notify != nullptr && notification->destroy != nullptr;
    }

    static bool validPayload(const polyglue_async_payload* payload) noexcept {
        return aligned(payload) && ((payload->data == nullptr) == (payload->destroy == nullptr));
    }

    static bool overlaps(const void* left, std::size_t leftSize, const void* right, std::size_t rightSize) noexcept {
        const auto leftAddress = reinterpret_cast<std::uintptr_t>(left);
        const auto rightAddress = reinterpret_cast<std::uintptr_t>(right);

        if (leftAddress <= rightAddress) {
            return rightAddress - leftAddress < leftSize;
        }

        return leftAddress - rightAddress < rightSize;
    }

    static polyglue_status validExecutor(const polyglue_executor* executor) noexcept {
        if (!aligned(executor) || executor->header.structSize != sizeof(*executor) || executor->isCurrent == nullptr || executor->submit == nullptr) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        return executor->header.abiVersion == POLYGLUE_ABI_VERSION ? POLYGLUE_OK : POLYGLUE_INCOMPATIBLE_ABI;
    }

    // Absent options leave every counter unbounded. A set limit is a positive count, so a zero maximum, a flag other than zero or one or reserved bits is a malformed descriptor.
    static polyglue_status contextLimits(const polyglue_context_options* options, ContextLimits& limits) noexcept {
        if (options == nullptr) {
            return POLYGLUE_OK;
        }

        if (!aligned(options) || options->header.structSize != sizeof(*options)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        if (options->header.abiVersion != POLYGLUE_ABI_VERSION) {
            return POLYGLUE_INCOMPATIBLE_ABI;
        }

        const polyglue_limit* const entries[] = {&options->providers, &options->operations, &options->cancellations, &options->values, &options->references, &options->attachments, &options->streams, &options->data};

        for (std::size_t index = 0; index < ContextLimits::count; ++index) {
            const auto& entry = *entries[index];

            if (entry.isSet > 1 || entry.reserved != 0 || (entry.isSet == 1 && entry.maximum == 0)) {
                return POLYGLUE_INVALID_DESCRIPTOR;
            }

            if (entry.isSet == 1) {
                limits.set(static_cast<ContextCounter>(index), entry.maximum);
            }
        }

        return POLYGLUE_OK;
    }

    // Executor names are short lowercase identifiers, and the owner executor is always bound at attach.
    static polyglue_status executorName(polyglue_bytes_view name, std::string& key) noexcept {
        if (name.data == nullptr || name.size == 0 || name.size > POLYGLUE_MAX_EXECUTOR_NAME_BYTES) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        for (uint64_t index = 0; index < name.size; ++index) {
            const auto byte = name.data[index];
            const auto lower = byte >= 'a' && byte <= 'z';
            const auto tail = byte == '_' || byte == '-' || (byte >= '0' && byte <= '9');

            if (!lower && (index == 0 || !tail)) {
                return POLYGLUE_INVALID_ARGUMENT;
            }
        }

        try {
            key.assign(reinterpret_cast<const char*>(name.data), static_cast<std::size_t>(name.size));
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        return POLYGLUE_OK;
    }

    template <typename Action, typename... Args>
    static polyglue_status callRuntime(Action action, Args&&... args) noexcept {
        try {
            return StatusCode::code((Runtime::instance().*action)(AbiArgument::forward(static_cast<Args&&>(args))...));
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        } catch (...) {
            return POLYGLUE_INTERNAL_ERROR;
        }
    }

    template <typename Operation>
    static polyglue_status withStream(polyglue_token token, TicketKind kind, Operation operation) noexcept {
        std::shared_ptr<Stream> stream;
        const auto status = callRuntime(&Runtime::findStream, token, kind, stream);

        if (status != POLYGLUE_OK) {
            return status;
        }

        try {
            return StatusCode::code(operation(*stream));
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        } catch (...) {
            return POLYGLUE_INTERNAL_ERROR;
        }
    }
};

}  // namespace polyglue

#endif
