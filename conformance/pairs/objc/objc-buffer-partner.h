#import "pairs-buffer-partner.h"
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The partner that Objective-C implements for views and shared bytes.
@interface ObjcBufferPartner : NSObject <PairsBufferPartner>

@end

NS_ASSUME_NONNULL_END
