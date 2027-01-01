#ifndef POLYGLUE_DART_JOB_HPP
#define POLYGLUE_DART_JOB_HPP

#include <polyglue/wire.h>

#include <cstdint>
#include <polyglue/dart/waiter.hpp>

namespace polyglue::dart {

// One call that native code queued for a Dart implementation. An async job keeps its request until its completion ends. A waiting job borrows the request of a caller on another thread, which waits until the isolate has run the call.
class Job {
   public:
    Job(std::uint32_t key, const abi::WireRequest& request) noexcept : storedKey(key), storedOwn(request), storedRequest(&storedOwn) {}
    Job(std::uint32_t key, abi::WireRequest& request, Waiter& waiter) noexcept : storedKey(key), storedOwn{}, storedRequest(&request), storedWaiter(&waiter) {}
    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;

    std::uint32_t key() const noexcept { return storedKey; }
    abi::WireRequest& request() const noexcept { return *storedRequest; }
    Waiter* waiter() const noexcept { return storedWaiter; }
    Job* next() const noexcept { return storedNext; }
    Job* previous() const noexcept { return storedPrevious; }

    void link(Job* previous, Job* next) noexcept {
        storedPrevious = previous;
        storedNext = next;
    }

   private:
    const std::uint32_t storedKey;
    abi::WireRequest storedOwn;
    abi::WireRequest* const storedRequest;
    Waiter* const storedWaiter = nullptr;
    Job* storedPrevious = nullptr;
    Job* storedNext = nullptr;
};

}  // namespace polyglue::dart

#endif
