#import <Foundation/Foundation.h>
#import "pairs-objc.h"

NS_ASSUME_NONNULL_BEGIN

/// The partner that Objective-C implements for async operations and streams.
@interface ObjcFlowPartner : NSObject <PairsFlowPartner>

@end

NS_ASSUME_NONNULL_END
