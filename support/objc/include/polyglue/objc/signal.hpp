#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/bridge.h>
#include <polyglue/notification.h>

#include <functional>
#include <memory>
#include <polyglue/runtime-call.hpp>

namespace polyglue::objc {

// Runs a function on a global queue when native code has news, such as an item of a stream or a reader that cancelled.
class Signal {
   public:
    using Watch = abi::Status(POLYGLUE_CALL*)(abi::Token, abi::Notification*, abi::ErrorDetails**);

    Signal() = delete;

    static void watch(abi::Token ticket, Watch watch, std::function<void()> ready) {
        auto owned = std::make_unique<std::function<void()>>(std::move(ready));
        abi::Notification notification{owned.get(), notify, forget};
        detail::RuntimeCall runtime;
        runtime.require(watch(ticket, &notification, runtime.details()));
        (void)owned.release();
    }

   private:
    static void POLYGLUE_CALL notify(void* data) noexcept {
        const auto ready = *static_cast<std::function<void()>*>(data);
        // clang-format off
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{ ready(); });
        // clang-format on
    }

    static void POLYGLUE_CALL forget(void* data) noexcept {
        @autoreleasepool {
            const std::unique_ptr<std::function<void()>> owned(static_cast<std::function<void()>*>(data));
        }
    }
};

}  // namespace polyglue::objc
