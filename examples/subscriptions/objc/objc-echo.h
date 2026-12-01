#pragma once

#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// The echo calls the C++ listener it receives and returns the subscription unchanged.
@interface ObjcEcho : NSObject <PolyGlueSubscriptionsEcho>
@end

NS_ASSUME_NONNULL_END
