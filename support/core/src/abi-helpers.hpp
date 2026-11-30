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

inline bool empty_token_output(const polyglue_token* output) noexcept {
    return aligned(output) && output->origin[0] == 0 && output->origin[1] == 0 && output->context == 0 && output->ticket == 0;
}

inline bool valid_notification(const polyglue_notification* notification) noexcept {
    return aligned(notification) && notification->data != nullptr && notification->notify != nullptr && notification->destroy != nullptr;
}

inline bool overlaps(const void* left, std::size_t left_size, const void* right, std::size_t right_size) noexcept {
    const auto left_address = reinterpret_cast<std::uintptr_t>(left);
    const auto right_address = reinterpret_cast<std::uintptr_t>(right);

    if (left_address <= right_address) {
        return right_address - left_address < left_size;
    }

    return left_address - right_address < right_size;
}

template <typename Action, typename... Args>
polyglue_status call_runtime(Action action, Args&&... args) noexcept {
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
