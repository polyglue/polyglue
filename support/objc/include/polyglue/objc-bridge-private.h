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
    static BOOL check(polyglue_status status, NSError *_Nullable *_Nullable error);
    static polyglue_status providerFailure(NSError *_Nullable error);
    static BOOL check(polyglue_status status, polyglue_error_details *_Nullable details, NSError *_Nullable *_Nullable error);
    static polyglue_status providerFailure(NSError *_Nullable error, polyglue_error_details *_Nullable *_Nullable details, const char *operation);
    static polyglue_status exceptionFailure(NSException *exception, polyglue_error_details *_Nullable *_Nullable details, const char *operation);
    static polyglue_status asyncFailure(NSError *_Nullable error);
    static void POLYGLUE_CALL destroyProvider(void *cookie);

   private:
    static NSString *text(polyglue_bytes_view view);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
