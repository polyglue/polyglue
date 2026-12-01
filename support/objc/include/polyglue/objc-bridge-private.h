#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/abi.h>

NS_ASSUME_NONNULL_BEGIN

namespace polyglue {

// Statuses become NSError values on the way into Objective-C, and provider errors become statuses on the way back.
class ObjcBridge {
   public:
    static BOOL check(polyglue_status status, NSError *_Nullable *_Nullable error);
    static polyglue_status providerFailure(NSError *_Nullable error);
    static polyglue_status asyncFailure(NSError *_Nullable error);
    static void POLYGLUE_CALL destroyProvider(void *cookie);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
