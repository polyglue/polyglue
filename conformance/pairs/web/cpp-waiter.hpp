#ifndef CONFORMANCE_PAIRS_CPP_WAITER_HPP
#define CONFORMANCE_PAIRS_CPP_WAITER_HPP

#include <emscripten.h>

#include <memory>
#include <polyglue/async-future.hpp>
#include <utility>

namespace conformance::pairs {

// Waits by suspending the WebAssembly stack while the event loop works, because a blocked page would never answer.
class CppWaiter {
   public:
    static constexpr bool hasThreads = false;

    static void pause(int milliseconds) {
        emscripten_sleep(static_cast<unsigned int>(milliseconds));
    }

    template <typename T>
    static T answer(polyglue::Future<T> future) {
        while (!future.await_ready()) {
            pause(1);
        }

        return future.get();
    }

    template <typename Subscription>
    static auto next(Subscription& subscription) {
        const auto ready = std::make_shared<bool>(false);
        subscription.watch([ready] { *ready = true; });

        while (!*ready) {
            pause(1);
        }

        return subscription.next();
    }
};

}  // namespace conformance::pairs

#endif
