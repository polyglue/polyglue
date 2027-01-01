#pragma once

#import <Foundation/Foundation.h>
#import <polyglue/objc/async-call.h>

#include <functional>
#include <memory>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-future.hpp>
#include <polyglue/objc/block.hpp>
#include <polyglue/objc/convert.hpp>
#include <type_traits>
#include <utility>

@interface PolyGlueAsyncCall ()
- (instancetype)initWithCancel:(std::function<void()>)cancel;
@end

namespace polyglue::objc {

// One async call of Objective-C. Its completion runs once on a global queue, also when the call never started.
template <typename R, typename Result>
class Operation {
   public:
    template <typename Completion, typename Start>
    static PolyGlueAsyncCall* run(const char* name, Completion completion, const Start& start) {
        std::shared_ptr<Future<Result>> future;

        try {
            future = std::make_shared<Future<Result>>(detail::AsyncAbi::future<Result>(start()));
            // clang-format off
            future->watch([future, name, completion] { deliver([future, name, completion] { finish(*future, name, completion); }); });
            // clang-format on
        } catch (...) {
            NSError* error = Failures::error(Failures::current(name, "call"));
            // clang-format off
            deliver([error, completion] { fail(completion, error); });
            // clang-format on
        }

        // clang-format off
        return [[PolyGlueAsyncCall alloc] initWithCancel:[future] {
            if (future) {
                (void)future->cancel();
            }
        }];
        // clang-format on
    }

   private:
    template <typename Work>
    static void deliver(Work work) {
        // clang-format off
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{ work(); });
        // clang-format on
    }

    template <typename Completion>
    static void finish(Future<Result>& future, const char* name, Completion completion) {
        NSError* error = nil;

        if constexpr (std::is_void_v<R>) {
            // clang-format off
            Failures::run(name, &error, [&] { future.get(); });
            // clang-format on
            Block<Completion>::call(completion, error);
        } else {
            typename Convert<R>::Type value{};
            // clang-format off
            const auto succeeded = Failures::run(name, &error, [&] {
                auto result = future.get();
                Limits limits;
                value = Failures::result([&] { return Convert<R>::write(std::move(result), limits); });
            });
            // clang-format on
            succeeded ? Block<Completion>::call(completion, value, error) : fail(completion, error);
        }
    }

    template <typename Completion>
    static void fail(Completion completion, NSError* error) {
        if constexpr (std::is_void_v<R>) {
            completion(error);
        } else {
            Block<Completion>::call(completion, typename Convert<R>::Type{}, error);
        }
    }
};

}  // namespace polyglue::objc
