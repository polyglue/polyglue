#ifndef POLYGLUE_ASYNC_ABI_HPP
#define POLYGLUE_ASYNC_ABI_HPP

#include <polyglue/bridge.h>

#include <cstdint>
#include <exception>
#include <memory>
#include <polyglue/async-completion.hpp>
#include <polyglue/async-future.hpp>
#include <polyglue/async-start.hpp>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/local-provider.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/type-contract.hpp>
#include <string_view>
#include <type_traits>
#include <utility>

namespace polyglue::detail {

// Starts the operations behind futures and completions.
class AsyncAbi {
   public:
    // Starts an operation on a provider. The body receives the invocation and the completion, and it lives with what it captured until the work ends.
    template <typename T, typename Body>
    static abi::Token start(abi::Token provider, abi::ContractId contract, std::uint32_t tableSize, const char* operation, Body body) {
        using Work = Invocation<T, Body>;
        auto work = std::make_unique<Work>(operation, std::move(body));
        abi::Payload payload{work.get(), Work::destroy, sizeof(Work)};
        abi::Token prepared{};
        RuntimeCall runtime;
        runtime.require(polyglue_async_prepare(Runtime::context(), provider, contract, tableSize, TypeContract<T>::value, Work::run, &payload, &prepared, runtime.details()));
        (void)work.release();

        abi::Token started{};
        const auto status = polyglue_async_start(prepared, &started, runtime.details());
        (void)polyglue_async_prepared_release(prepared, nullptr);
        runtime.require(status);
        return started;
    }

    // Starts an operation that this program runs itself.
    template <typename T, typename Body>
    static Future<T> run(const char* operation, Body body) {
        // clang-format off
        return future<T>(start<T>(LocalProvider::owner(), LocalProvider::contract, sizeof(abi::AbiHeader), operation, [body = std::move(body)](const abi::AsyncInvocation&, Completion<T> completion) mutable { body(std::move(completion)); }));
        // clang-format on
    }

    template <typename T>
    static Future<T> future(abi::Token operation) {
        return Future<T>(operation);
    }

    // Finishes a completion with the result of a future, and cancels the future when the caller of the completion cancels.
    template <typename T>
    static void forward(Future<T> future, Completion<T> completion) {
        const auto source = std::make_shared<Future<T>>(std::move(future));
        const auto target = std::make_shared<Completion<T>>(std::move(completion));
        // clang-format off
        (void)target->onCancel([source] { (void)source->cancel(); });
        source->watch([source, target] { AsyncAbi::finish(*source, *target); });
        // clang-format on
    }

    // Fails a completion with an error that keeps its operation, its phase and its message. An error that names no operation belongs to the call of the completion.
    template <typename T>
    static Status fail(const Completion<T>& completion, const RuntimeError& error) noexcept {
        const auto& known = error.details();
        const auto& token = completion.storedCompletion;
        const auto operation = !known.operation().empty() || token.operation == nullptr ? std::string_view(known.operation()) : std::string_view(token.operation);
        const auto phase = known.phase().empty() ? std::string_view("provider") : std::string_view(known.phase());
        abi::ErrorDetails* details = nullptr;
        ErrorDetailsAbi::publish(&details, error.status(), operation, phase, known.empty() ? std::string_view(error.what()) : std::string_view(known.message()));

        // Without memory for the details, the call still fails with its status.
        return details == nullptr ? completion.fail(error.status()) : static_cast<Status>(polyglue_async_settle_failure(token.completion, TypeContract<T>::value, details, nullptr));
    }

    template <typename T>
    static void fail(const Completion<T>& completion, std::exception_ptr failure) noexcept {
        try {
            std::rethrow_exception(failure);
        } catch (...) {
            (void)fail(completion, Failure::current("", "provider"));
        }
    }

    // Hands the right to finish the call to the C ABI.
    template <typename T>
    static abi::Completion release(Completion<T>& completion) noexcept {
        return std::exchange(completion.storedCompletion, {});
    }

    template <typename T>
    static abi::Completion token(const Completion<T>& completion) noexcept {
        return completion.storedCompletion;
    }

   private:
    template <typename T, typename Body>
    class Invocation {
       public:
        Invocation(const char* operation, Body body) : storedOperation(operation), storedBody(std::move(body)) {}

        static void POLYGLUE_CALL destroy(void* work) noexcept { const std::unique_ptr<Invocation> owned(static_cast<Invocation*>(work)); }

        static abi::Status POLYGLUE_CALL run(const abi::AsyncInvocation* invocation) noexcept {
            auto& work = *static_cast<Invocation*>(const_cast<void*>(invocation->arguments));
            const abi::Completion token{invocation->completion, invocation->execution, work.storedOperation};
            Completion<T> completion(token);
            const AsyncStart start(invocation->execution);
            std::exception_ptr failure;

            try {
                work.storedBody(*invocation, std::move(completion));
            } catch (...) {
                failure = std::current_exception();
            }

            // An exception destroys the completion before a handler reads its message, so the handles come back here.
            const Completion<T> abandoned(start.abandoned() ? token : abi::Completion{});

            if (failure != nullptr) {
                fail(abandoned.valid() ? abandoned : completion, failure);
            }

            return Status::Ok;
        }

       private:
        const char* storedOperation;
        Body storedBody;
    };

    template <typename T>
    static void finish(Future<T>& source, const Completion<T>& target) noexcept {
        try {
            if constexpr (std::is_void_v<T>) {
                source.get();
                (void)target.complete();
            } else {
                (void)target.complete(source.get());
            }
        } catch (...) {
            fail(target, std::current_exception());
        }
    }
};

}  // namespace polyglue::detail

#endif
