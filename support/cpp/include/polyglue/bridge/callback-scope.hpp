#ifndef POLYGLUE_BRIDGE_CALLBACK_SCOPE_HPP
#define POLYGLUE_BRIDGE_CALLBACK_SCOPE_HPP

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/async-callback.hpp>
#include <polyglue/async-future.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <type_traits>
#include <utility>
#include <vector>

namespace polyglue::bridge {

// The callbacks lent to one call. They fail with StaleHandle once the call ended, also when the implementation kept them.
class CallbackScope {
   public:
    CallbackScope() = default;
    CallbackScope(CallbackScope&&) = default;
    CallbackScope& operator=(CallbackScope&&) = delete;

    ~CallbackScope() {
        for (const auto& loan : storedLoans) {
            loan->end();
        }
    }

    // Any other value moves on as it is.
    template <typename T>
        requires(!std::is_reference_v<T>)
    T lend(T&& value) {
        return std::move(value);
    }

    template <typename Result, typename... Arguments>
    std::function<Result(Arguments...)> lend(std::function<Result(Arguments...)> function) {
        return function ? borrow<Result, Arguments...>(std::move(function)) : std::move(function);
    }

    template <typename Result, typename... Arguments>
    AsyncCallback<Result(Arguments...)> lend(AsyncCallback<Result(Arguments...)> callback) {
        return callback ? AsyncCallback<Result(Arguments...)>::starting(borrow<Future<Result>, Arguments...>(std::move(callback))) : std::move(callback);
    }

    template <typename T>
    std::optional<T> lend(std::optional<T> value) {
        return value ? std::optional<T>(lend(std::move(*value))) : std::nullopt;
    }

    // A callback the implementation may keep crosses as it is.
    template <bool Kept, typename T>
    T lendUnless(T&& value) {
        if constexpr (Kept) {
            return std::move(value);
        } else {
            return lend(std::move(value));
        }
    }

   private:
    class Loan {
       public:
        virtual ~Loan() = default;
        virtual void end() noexcept = 0;
    };

    template <typename Result, typename... Arguments>
    class Lent final : public Loan {
       public:
        explicit Lent(std::function<Result(Arguments...)> function) : storedFunction(std::make_shared<const std::function<Result(Arguments...)>>(std::move(function))) {}

        Result call(Arguments... arguments) {
            const auto function = current();

            if (!function) {
                throw RuntimeError(Status::StaleHandle);
            }

            return (*function)(std::move(arguments)...);
        }

        // The function is destroyed after the lock, because it holds code of the app.
        void end() noexcept override {
            std::shared_ptr<const std::function<Result(Arguments...)>> ended;
            const std::lock_guard lock(storedMutex);
            ended.swap(storedFunction);
        }

       private:
        std::shared_ptr<const std::function<Result(Arguments...)>> current() {
            const std::lock_guard lock(storedMutex);
            return storedFunction;
        }

        std::mutex storedMutex;
        std::shared_ptr<const std::function<Result(Arguments...)>> storedFunction;
    };

    template <typename Result, typename... Arguments, typename Function>
    std::function<Result(Arguments...)> borrow(Function function) {
        const auto lent = std::make_shared<Lent<Result, Arguments...>>(std::move(function));
        storedLoans.push_back(lent);
        // clang-format off
        return [lent](Arguments... arguments) { return lent->call(std::move(arguments)...); };
        // clang-format on
    }

    std::vector<std::shared_ptr<Loan>> storedLoans;
};

}  // namespace polyglue::bridge

#endif
