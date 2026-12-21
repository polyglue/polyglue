#ifndef APP_ADVANCED_CPP_ERRAND_HPP
#define APP_ADVANCED_CPP_ERRAND_HPP

#include <coroutine>
#include <exception>

namespace app::advanced::fixture {

// A coroutine nobody awaits. It completes its operation itself, so its frame frees itself when it ends.
class Errand {
   public:
    class promise_type {
       public:
        Errand get_return_object() noexcept {
            return {};
        }

        std::suspend_never initial_suspend() noexcept {
            return {};
        }

        std::suspend_never final_suspend() noexcept {
            return {};
        }

        void return_void() noexcept {}

        void unhandled_exception() noexcept {
            std::terminate();
        }
    };
};

}  // namespace app::advanced::fixture

#endif
