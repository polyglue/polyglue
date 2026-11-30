#ifndef POLYGLUE_ABI_HELPERS_HPP
#define POLYGLUE_ABI_HELPERS_HPP

#include <polyglue/notification.h>

#include <cstddef>
#include <cstdint>
#include <new>

#include "runtime.hpp"

namespace polyglue::abi {

template <typename T>
bool aligned(const T* pointer) noexcept {
    return pointer != nullptr && reinterpret_cast<std::uintptr_t>(pointer) % alignof(T) == 0;
}

inline bool emptyTokenOutput(const polyglue_token* output) noexcept {
    return aligned(output) && output->origin[0] == 0 && output->origin[1] == 0 && output->context == 0 && output->ticket == 0;
}

inline bool validNotification(const polyglue_notification* notification) noexcept {
    return aligned(notification) && notification->data != nullptr && notification->notify != nullptr && notification->destroy != nullptr;
}

inline bool overlaps(const void* left, std::size_t leftSize, const void* right, std::size_t rightSize) noexcept {
    const auto leftAddress = reinterpret_cast<std::uintptr_t>(left);
    const auto rightAddress = reinterpret_cast<std::uintptr_t>(right);

    if (leftAddress <= rightAddress) {
        return rightAddress - leftAddress < leftSize;
    }

    return leftAddress - rightAddress < rightSize;
}

template <typename Action, typename... Args>
polyglue_status callRuntime(Action action, Args&&... args) noexcept {
    try {
        return (polyglue::Runtime::instance().*action)(static_cast<Args&&>(args)...);
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

}  // namespace polyglue::abi

#endif
