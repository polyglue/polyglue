#ifndef POLYGLUE_ASYNC_CALLBACK_HPP
#define POLYGLUE_ASYNC_CALLBACK_HPP

#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/async-future.hpp>
#include <tuple>
#include <type_traits>
#include <utility>

namespace polyglue {

template <typename Signature>
class AsyncCallback;

// A callback that answers later. Its function finishes the call through the completion it receives, and its caller gets a future. Copies share one function.
template <typename T, typename... Arguments>
class AsyncCallback<T(Arguments...)> {
   public:
    using Function = std::function<void(Arguments..., Completion<T>)>;

    AsyncCallback() noexcept = default;
    AsyncCallback(std::nullptr_t) noexcept {}

    template <typename Callable>
        requires(!std::same_as<std::remove_cvref_t<Callable>, AsyncCallback> && std::constructible_from<Function, Callable>)
    AsyncCallback(Callable&& callable) {
        Function function(std::forward<Callable>(callable));

        if (function) {
            storedFunction = std::make_shared<const Function>(std::move(function));
        }
    }

    explicit operator bool() const noexcept { return storedFunction || storedStart; }

    Future<T> operator()(Arguments... arguments) const {
        require();

        if (storedStart) {
            return storedStart(std::move(arguments)...);
        }

        // clang-format off
        return detail::AsyncAbi::run<T>("", [function = storedFunction, arguments = std::tuple<Arguments...>(std::move(arguments)...)](Completion<T> completion) mutable {
            std::apply([&](Arguments&... values) { (*function)(std::move(values)..., std::move(completion)); }, arguments);
        });
        // clang-format on
    }

    // A callback that another party starts, such as another language.
    static AsyncCallback starting(std::function<Future<T>(Arguments...)> start) {
        AsyncCallback callback;
        callback.storedStart = std::move(start);
        return callback;
    }

    // Runs the callback for a call that already has its completion.
    void run(Arguments... arguments, Completion<T> completion) const {
        require();

        if (storedFunction) {
            (*storedFunction)(std::move(arguments)..., std::move(completion));
        } else {
            detail::AsyncAbi::forward(storedStart(std::move(arguments)...), std::move(completion));
        }
    }

   private:
    // An empty callback fails like an empty std::function.
    void require() const {
        if (!*this) {
            throw std::bad_function_call();
        }
    }

    std::shared_ptr<const Function> storedFunction;
    std::function<Future<T>(Arguments...)> storedStart;
};

}  // namespace polyglue

#endif
