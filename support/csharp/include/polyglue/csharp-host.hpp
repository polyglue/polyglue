#ifndef POLYGLUE_CSHARP_HOST_HPP
#define POLYGLUE_CSHARP_HOST_HPP

#include <polyglue/abi.h>

#include <atomic>
#include <cstdint>
#include <polyglue/byte-values.hpp>

#if defined(_WIN32)
#define POLYGLUE_CSHARP_EXPORT __declspec(dllexport)
#else
#define POLYGLUE_CSHARP_EXPORT __attribute__((visibility("default")))
#endif

namespace polyglue::csharp {

using Dispatch = polyglue_status(POLYGLUE_CALL*)(std::intptr_t, std::uint32_t, const std::uint64_t*, const detail::ByteValues*, std::uint64_t*, detail::ByteValues*);
using Release = void(POLYGLUE_CALL*)(std::intptr_t);
using Ready = void(POLYGLUE_CALL*)(std::intptr_t);
using Deliver = polyglue_status(POLYGLUE_CALL*)(std::intptr_t, const std::uint64_t*, const detail::ByteValues*);

// The managed entry points of the process. The CLR attaches native threads itself, so native code may call them from any thread once .NET registered them.
class Host {
   public:
    static polyglue_status attach(Dispatch dispatch, Release release, Ready ready) noexcept {
        if (dispatch == nullptr || release == nullptr || ready == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        storedDispatch.store(dispatch, std::memory_order_release);
        storedRelease.store(release, std::memory_order_release);
        storedReady.store(ready, std::memory_order_release);
        return POLYGLUE_OK;
    }

    static polyglue_status dispatch(std::intptr_t key, std::uint32_t operation, const std::uint64_t* input, const detail::ByteValues* inputValues, std::uint64_t* output, detail::ByteValues* outputValues) noexcept {
        const auto entry = storedDispatch.load(std::memory_order_acquire);
        return entry == nullptr ? POLYGLUE_INVALID_STATE : entry(key, operation, input, inputValues, output, outputValues);
    }

    static void release(std::intptr_t key) noexcept {
        const auto entry = storedRelease.load(std::memory_order_acquire);

        if (entry != nullptr) {
            entry(key);
        }
    }

    static void ready(std::intptr_t key) noexcept {
        const auto entry = storedReady.load(std::memory_order_acquire);

        if (entry != nullptr) {
            entry(key);
        }
    }

   private:
    static inline std::atomic<Dispatch> storedDispatch{nullptr};
    static inline std::atomic<Release> storedRelease{nullptr};
    static inline std::atomic<Ready> storedReady{nullptr};
};

}  // namespace polyglue::csharp

#endif
