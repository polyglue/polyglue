#ifndef CONFORMANCE_PAIRS_CPP_WAITER_HPP
#define CONFORMANCE_PAIRS_CPP_WAITER_HPP

#include <chrono>
#include <polyglue/async-future.hpp>
#include <thread>
#include <utility>

namespace conformance::pairs {

// Waits on the thread of the caller while other threads work.
class CppWaiter {
   public:
    static constexpr bool hasThreads = true;

    static void pause(int milliseconds) {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }

    template <typename T>
    static T answer(polyglue::Future<T> future) {
        return future.get();
    }

    template <typename Subscription>
    static auto next(Subscription& subscription) {
        return subscription.next();
    }
};

}  // namespace conformance::pairs

#endif
