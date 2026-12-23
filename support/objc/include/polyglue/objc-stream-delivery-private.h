#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// Answers one read of a stream an Objective-C producer creates. The deliver block owns it, so a producer that drops the block without calling it still answers the read, as a provider failure.
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcStreamDelivery : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithReceiver:(void (^)(id _Nullable item, NSError *_Nullable error))receiver;
// Only the first delivery answers the read, so a late one never answers the read after it.
- (void)deliver:(id _Nullable)item error:(NSError *_Nullable)error;
@end

NS_ASSUME_NONNULL_END
