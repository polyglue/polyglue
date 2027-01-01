#pragma once

#import <Foundation/Foundation.h>

#include <atomic>
#include <memory>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/objc/convert.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::objc {

// The completion block that an implementation calls with its answer. Only its first call counts, and a block that goes without one fails the operation.
template <typename R, typename Result>
class Answer {
   public:
    // The scope keeps the callbacks that the caller lends until the answer.
    Answer(Completion<Result> completion, const char* name, std::shared_ptr<const void> scope) : storedCompletion(std::move(completion)), storedName(name), storedScope(std::move(scope)) {}

    // A block keeps a copy of a value and not of what a reference names, so the answer comes by value.
    static auto block(const std::shared_ptr<Answer> answer) {
        if constexpr (std::is_void_v<R>) {
            // clang-format off
            return ^(NSError *error) { answer->finish(error, [&] { answer->storedCompletion.complete(); }); };
            // clang-format on
        } else {
            // clang-format off
            return ^(typename Convert<R>::Type value, NSError *error) {
                answer->finish(error, [&] {
                    Limits limits;
                    answer->storedCompletion.complete(Failures::result([&] { return Convert<R>::read(value, limits); }));
                });
            };
            // clang-format on
        }
    }

    // Fails the operation with the exception of a handler, unless it was answered before.
    void fail() noexcept {
        if (!storedAnswered.exchange(true)) {
            detail::AsyncAbi::fail(storedCompletion, Failures::current(storedName, "provider"));
        }
    }

   private:
    template <typename Complete>
    void finish(NSError* error, const Complete& complete) noexcept {
        if (storedAnswered.exchange(true)) {
            return;
        }

        try {
            if (error != nil) {
                throw Failures::provider(error, storedName);
            }

            complete();
        } catch (...) {
            detail::AsyncAbi::fail(storedCompletion, Failures::current(storedName, "provider"));
        }
    }

    const Completion<Result> storedCompletion;
    const char* const storedName;
    const std::shared_ptr<const void> storedScope;
    std::atomic<bool> storedAnswered = false;
};

}  // namespace polyglue::objc
