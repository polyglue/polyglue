#ifndef POLYGLUE_JNI_WORK_HPP
#define POLYGLUE_JNI_WORK_HPP

#include <jni.h>

#include <memory>
#include <mutex>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/global.hpp>
#include <polyglue/jni/invocation.hpp>
#include <polyglue/jni/native.hpp>
#include <polyglue/jni/result-check.hpp>
#include <polyglue/jni/signal.hpp>
#include <polyglue/jni/thread.hpp>
#include <polyglue/runtime-error.hpp>
#include <tuple>
#include <type_traits>
#include <utility>

namespace polyglue::jni {

// The native part of a ProviderCall: one async call that Kotlin or Java code answers.
class Work : public Native {
   public:
    // Calls the method of the implementation. What it throws stays pending, so the code that runs the call sees the exception itself.
    virtual jobject invoke(Environment& env, jobject continuation) = 0;
    virtual void succeed(Environment& env, jobject value) = 0;
    virtual void fail(const RuntimeError& error) = 0;
    virtual void onCancel(Environment& env, jobject signal) = 0;

    // Hands the call to the coroutine or the future that runs it.
    template <typename Language>
    static void run(Environment& env, std::unique_ptr<Work> work, jobject scope) {
        static const ClassLookup type("polyglue/support/ProviderCall");
        static const MethodLookup constructor(type, "<init>", constructorSignature);
        static const ClassLookup calls(Language::calls);
        // clang-format off
        static const StaticMethodLookup method(calls, "run", [](const Environment&) { return std::string("(Lpolyglue/support/ProviderCall;Ljava/lang/Object;)V"); });
        // clang-format on
        const auto call = wrap(env, type, constructor, std::move(work));
        env->CallStaticVoidMethod(calls.get(env).get(), method.get(env), call.get(), scope);
        env.check();
    }
};

template <typename Language, typename Signature>
class PendingWork;

template <typename Language, typename R, typename... T>
class PendingWork<Language, R(T...)> final : public Work {
   public:
    template <typename Item>
    struct ResultOf {
        using Type = typename Convert<Item, Language>::Value;
    };

    template <typename Item>
        requires std::is_void_v<Item>
    struct ResultOf<Item> {
        using Type = void;
    };

    using Result = typename ResultOf<R>::Type;

    // The owner keeps what the call borrows, such as the callbacks its caller lends.
    PendingWork(std::shared_ptr<const Global> target, const MethodLookup& method, Completion<Result> completion, std::shared_ptr<const void> owner, const typename Convert<T, Language>::Value&... values)
        : storedTarget(std::move(target)), storedMethod(method), storedCompletion(std::make_shared<const Completion<Result>>(std::move(completion))), storedOwner(std::move(owner)), storedValues(values...) {}

    jobject invoke(Environment& env, jobject continuation) override {
        // The implementation has its own references once it runs.
        const auto held = std::move(storedValues);
        const auto target = std::move(storedTarget);
        // clang-format off
        return std::apply([&](const auto&... values) {
            Arguments<Language, T...> arguments(env, values...);
            arguments.add(continuation);
            return env->CallObjectMethodA(target->get(), storedMethod.get(env), arguments.values());
        }, held);
        // clang-format on
    }

    void succeed(Environment& env, jobject value) override {
        const auto completion = take();

        if (!completion) {
            return;
        }

        try {
            if constexpr (std::is_void_v<R>) {
                (void)completion->complete();
            } else {
                // clang-format off
                (void)completion->complete(ResultCheck::run([&] { return Convert<R, Language>::readObject(env, value); }));
                // clang-format on
            }
        } catch (...) {
            (void)detail::AsyncAbi::fail(*completion, detail::Failure::current("", "provider"));
        }

        storedOwner.reset();
    }

    void fail(const RuntimeError& error) override {
        if (const auto completion = take()) {
            (void)detail::AsyncAbi::fail(*completion, error);
            storedOwner.reset();
        }
    }

    void onCancel(Environment& env, jobject signal) override {
        std::shared_ptr<const Completion<Result>> completion;

        {
            const std::lock_guard lock(storedMutex);
            completion = storedCompletion;
        }

        if (completion) {
            (void)completion->onCancel(Signal::function(env, signal));
        }
    }

   private:
    // Only the first answer counts.
    std::shared_ptr<const Completion<Result>> take() {
        const std::lock_guard lock(storedMutex);
        return std::exchange(storedCompletion, nullptr);
    }

    std::shared_ptr<const Global> storedTarget;
    const MethodLookup& storedMethod;
    std::mutex storedMutex;
    std::shared_ptr<const Completion<Result>> storedCompletion;
    std::shared_ptr<const void> storedOwner;
    std::tuple<typename Convert<T, Language>::Value...> storedValues;
};

}  // namespace polyglue::jni

#endif
