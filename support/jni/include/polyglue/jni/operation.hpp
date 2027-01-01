#ifndef POLYGLUE_JNI_OPERATION_HPP
#define POLYGLUE_JNI_OPERATION_HPP

#include <jni.h>

#include <memory>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-future.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/convert-containers.hpp>
#include <polyglue/jni/errors.hpp>
#include <polyglue/jni/global.hpp>
#include <polyglue/jni/native.hpp>
#include <polyglue/jni/result-check.hpp>
#include <polyglue/jni/thread.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::jni {

// The native part of a NativeCall: one async call that Kotlin or Java code waits for.
class Operation : public Native {
   public:
    // Gives the answer to an AsyncOutcome once, on the thread that finished the call.
    virtual void watch(Environment& env, jobject outcome) = 0;
    virtual void cancel() noexcept = 0;

    // Returns what the language gives its caller: a future in Java, and in Kotlin the marker of a suspended function or its result.
    template <typename Language, std::same_as<jobject>... Continuation>
    static jobject await(Environment& env, std::unique_ptr<Operation> operation, Continuation... continuation) {
        static const ClassLookup type("polyglue/support/NativeCall");
        static const MethodLookup constructor(type, "<init>", constructorSignature);
        static const ClassLookup calls(Language::calls);
        // clang-format off
        static const StaticMethodLookup method(calls, "await", [](const Environment&) { return std::string(Language::callSignature); });
        // clang-format on
        const auto call = wrap(env, type, constructor, std::move(operation));
        const jobject answer = env->CallStaticObjectMethod(calls.get(env).get(), method.get(env), call.get(), continuation...);

        // What a suspended function throws, such as the cancellation of its coroutine, reaches the caller as it is once the native function returns.
        if constexpr (sizeof...(Continuation) != 0) {
            return answer;
        } else {
            return env.own(answer).release();
        }
    }

    // The failed future of a call that never started.
    static jobject refuse(const Environment& env, const RuntimeError& error);

   protected:
    // What the JVM runs when the answer is there.
    static void succeed(const Environment& env, jobject outcome, jobject value);
    static void fail(const Environment& env, jobject outcome, const RuntimeError& error);
};

template <typename Language, typename R, typename Result>
class RunningOperation final : public Operation {
   public:
    RunningOperation(abi::Token operation, const char* name) : storedFuture(std::make_shared<Future<Result>>(detail::AsyncAbi::future<Result>(operation))), storedName(name) {}

    void watch(Environment& env, jobject outcome) override {
        const auto target = std::make_shared<const Global>(env, outcome);
        // clang-format off
        storedFuture->watch([future = storedFuture, target, name = storedName] { deliver(*future, target->get(), name); });
        // clang-format on
    }

    void cancel() noexcept override { (void)storedFuture->cancel(); }

   private:
    static void deliver(Future<Result>& future, jobject outcome, const char* name) noexcept {
        const Thread thread;

        // A JVM that ends has nobody left who waits.
        if (thread.environment() == nullptr) {
            return;
        }

        Environment env(thread.environment());

        try {
            if constexpr (std::is_void_v<Result>) {
                future.get();
                succeed(env, outcome, ConvertUnit<Language>::write(env).get());
            } else {
                auto result = future.get();
                // clang-format off
                const Local<jobject> value = ResultCheck::run([&] { return Convert<R, Language>::writeObject(env, std::move(result)); });
                // clang-format on
                succeed(env, outcome, value.get());
            }
        } catch (...) {
            fail(env, outcome, detail::Failure::current(name, "call"));
        }
    }

    const std::shared_ptr<Future<Result>> storedFuture;
    const char* const storedName;
};

}  // namespace polyglue::jni

#endif
