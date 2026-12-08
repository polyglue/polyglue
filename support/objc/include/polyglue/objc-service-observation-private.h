#pragma once

#import <polyglue/objc-service-observation.h>
#include <polyglue/service.h>

NS_ASSUME_NONNULL_BEGIN

@interface PolyGlueObjcServiceObservation ()
+ (nullable instancetype)observeService:(polyglue::abi::ServiceKey)key queue:(dispatch_queue_t)queue handler:(void (^)(void))handler error:(NSError *_Nullable *_Nullable)error;
@end

NS_ASSUME_NONNULL_END
