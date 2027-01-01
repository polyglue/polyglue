#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/data.h>

#include <exception>
#include <polyglue/runtime-call.hpp>
#include <polyglue/status.hpp>

namespace polyglue::objc {

// Runs a block of Objective-C while the runtime keeps the bytes of a shared buffer in place. An exception of the block passes over the runtime.
template <typename View>
class DataAccess {
   public:
    using Block = void (^)(View view);

    static void run(abi::Status (*function)(abi::Token, abi::Status (*)(void*, View), void*, abi::ErrorDetails**), abi::Token owner, NS_NOESCAPE Block block) {
        DataAccess access(block);
        detail::RuntimeCall runtime;
        const auto status = function(owner, enter, &access, runtime.details());

        if (access.storedError) {
            std::rethrow_exception(access.storedError);
        }

        runtime.require(status);
    }

   private:
    explicit DataAccess(NS_NOESCAPE Block block) : storedBlock(block) {}

    static abi::Status POLYGLUE_CALL enter(void* cookie, View view) noexcept {
        auto& access = *static_cast<DataAccess*>(cookie);

        try {
            access.storedBlock(view);
            return Status::Ok;
        } catch (...) {
            access.storedError = std::current_exception();
            return Status::ProviderFailed;
        }
    }

    Block storedBlock;
    std::exception_ptr storedError;
};

}  // namespace polyglue::objc
