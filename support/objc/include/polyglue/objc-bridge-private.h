#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/abi.h>
#include <polyglue/error-details.h>
#include <polyglue/error-details-abi.hpp>

NS_ASSUME_NONNULL_BEGIN

namespace polyglue {

// Statuses become NSError values on the way into Objective-C, and provider errors become statuses on the way back.
class ObjcBridge {
   public:
    static BOOL check(abi::Status status, NSError *_Nullable *_Nullable error);
    // Throws a RuntimeError for a failed status, which the glue around every conversion turns into the status of the call.
    static void require(abi::Status status);
    static Status providerFailure(NSError *_Nullable error);
    static BOOL check(abi::Status status, abi::ErrorDetails *_Nullable details, NSError *_Nullable *_Nullable error);
    static Status providerFailure(NSError *_Nullable error, abi::ErrorDetails *_Nullable *_Nullable details, const char *operation);
    static Status exceptionFailure(NSException *exception, abi::ErrorDetails *_Nullable *_Nullable details, const char *operation);
    static void POLYGLUE_CALL destroyProvider(void *cookie);

   private:
    static NSString *text(abi::BytesView view);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
