#ifndef POLYGLUE_CSHARP_HOST_HPP
#define POLYGLUE_CSHARP_HOST_HPP

#include <polyglue/abi.h>
#include <polyglue/service.h>

#include <atomic>
#include <cstdint>
#include <polyglue/byte-values.hpp>
#include <polyglue/csharp-job.hpp>
#include <string_view>

#if defined(_WIN32)
#define POLYGLUE_CSHARP_EXPORT __declspec(dllexport)
#else
#define POLYGLUE_CSHARP_EXPORT __attribute__((visibility("default")))
#endif

namespace polyglue::csharp {

using Dispatch = abi::Status(POLYGLUE_CALL*)(std::intptr_t, std::uint32_t, const std::uint64_t*, const detail::ByteValues*, std::uint64_t*, detail::ByteValues*);
using Start = abi::Status(POLYGLUE_CALL*)(std::intptr_t, std::uint32_t, const std::uint64_t*, const detail::ByteValues*, Job*, std::uint64_t*, detail::ByteValues*);
using Release = void(POLYGLUE_CALL*)(std::intptr_t);
using Ready = void(POLYGLUE_CALL*)(std::intptr_t);
using Signal = void(POLYGLUE_CALL*)(std::intptr_t);
using Deliver = abi::Status(POLYGLUE_CALL*)(std::intptr_t, const std::uint64_t*, const detail::ByteValues*);
using Create = abi::Status(POLYGLUE_CALL*)(const std::uint8_t*, std::size_t, abi::ErrorDetails**);

// The managed entry points of the process. The CLR attaches native threads itself, so native code may call them from any thread once .NET registered them.
class Host {
   public:
    // The creator is bound last, so a creation never reaches C# before its other entry points are registered.
    static Status attach(Dispatch dispatch, Start start, Release release, Ready ready, Signal signal, Create create) noexcept {
        if (dispatch == nullptr || start == nullptr || release == nullptr || ready == nullptr || signal == nullptr || create == nullptr) {
            return Status::InvalidArgument;
        }

        storedDispatch.store(dispatch, std::memory_order_release);
        storedStart.store(start, std::memory_order_release);
        storedRelease.store(release, std::memory_order_release);
        storedReady.store(ready, std::memory_order_release);
        storedSignal.store(signal, std::memory_order_release);
        storedCreate.store(create, std::memory_order_release);
        return static_cast<Status>(polyglue_service_bind_creator(abi::serviceLanguageCsharp, nullptr, createImplementation, nullptr));
    }

    // C# finds the implementation by the service identity in the table its module initializers filled, so the name the binary declared only labels messages.
    static abi::Status POLYGLUE_CALL createImplementation(void*, abi::ServiceKey key, abi::BytesView, abi::ErrorDetails** details) noexcept {
        const auto entry = storedCreate.load(std::memory_order_acquire);
        return entry == nullptr ? Status::NotReady : entry(key.identity.data, static_cast<std::size_t>(key.identity.size), details);
    }

    static Status dispatch(std::intptr_t key, std::uint32_t operation, const std::uint64_t* input, const detail::ByteValues* inputValues, std::uint64_t* output, detail::ByteValues* outputValues) noexcept {
        const auto entry = storedDispatch.load(std::memory_order_acquire);
        return entry == nullptr ? Status::InvalidState : static_cast<Status>(entry(key, operation, input, inputValues, output, outputValues));
    }

    // C# owns the job once it returns OK, and ends it when the implementation's task finishes.
    static Status start(std::intptr_t key, std::uint32_t operation, const std::uint64_t* input, const detail::ByteValues* inputValues, Job* job) noexcept {
        const auto entry = storedStart.load(std::memory_order_acquire);
        return entry == nullptr ? Status::InvalidState : static_cast<Status>(entry(key, operation, input, inputValues, job, job->output(), job->outputValues()));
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

    // Runs a service observation's listener on the thread that changed the slot.
    static void signal(std::intptr_t key) noexcept {
        const auto entry = storedSignal.load(std::memory_order_acquire);

        if (entry != nullptr) {
            entry(key);
        }
    }

   private:
    static inline std::atomic<Dispatch> storedDispatch{nullptr};
    static inline std::atomic<Start> storedStart{nullptr};
    static inline std::atomic<Release> storedRelease{nullptr};
    static inline std::atomic<Ready> storedReady{nullptr};
    static inline std::atomic<Signal> storedSignal{nullptr};
    static inline std::atomic<Create> storedCreate{nullptr};
};

// Declares one implementation the IDL names in C# while the app binary loads. A declaration that cannot be recorded leaves the service without one, so its first call fails with MissingService.
class Declaration {
   public:
    Declaration(abi::ServiceKey key, std::string_view implementation) noexcept {
        polyglue_service_declare(key, abi::serviceLanguageCsharp, {reinterpret_cast<const std::uint8_t*>(implementation.data()), implementation.size()}, nullptr);
    }
};

}  // namespace polyglue::csharp

#endif
