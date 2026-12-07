#ifndef POLYGLUE_ASYNC_ABI_HPP
#define POLYGLUE_ASYNC_ABI_HPP

#include <polyglue/async.h>

#include <polyglue/async-completion.hpp>
#include <polyglue/async-future.hpp>
#include <string_view>
#include <utility>

namespace polyglue::detail {

// Generated glue creates completions and futures from C async tickets, which application code never sees.
class AsyncAbi {
   public:
    AsyncAbi() = delete;

    template <typename T>
    static Completion<T> completion(polyglue_token completion, polyglue_token execution, typename Completion<T>::Submit submit, typename Completion<T>::Fail fail, typename Completion<T>::FailDetails failDetails, std::string_view operation) noexcept {
        return Completion<T>(completion, execution, submit, fail, failDetails, operation);
    }

    template <typename T, typename Start>
    static Future<T> start(Start&& start, typename Future<T>::Take take) {
        return Future<T>::start(std::forward<Start>(start), take);
    }
};

}  // namespace polyglue::detail

#endif
