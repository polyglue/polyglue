#ifndef SAMPLE_TRANSPORT_DETACHED_CHECK_HPP
#define SAMPLE_TRANSPORT_DETACHED_CHECK_HPP

#include <coroutine>
#include <exception>

namespace sample::transport {

// An eager coroutine that owns itself. It starts on the caller's thread, resumes on whichever thread completes the future it awaits and frees its frame when it ends, so the caller never waits for it.
class DetachedCheck {
   public:
    struct promise_type {
        DetachedCheck get_return_object() noexcept { return {}; }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend() noexcept { return {}; }
        void return_void() noexcept {}
        void unhandled_exception() noexcept { std::terminate(); }
    };
};

}  // namespace sample::transport

#endif
