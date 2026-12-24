#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The connection of the Objective-C code of the app to the process runtime. The first use opens it.
NS_SWIFT_NAME(ObjectiveCHost)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcHost : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Clears the services Objective-C set, ends its observations and waits until native code has released every object and block it holds. Services that other languages set keep working.
///
/// It fails with DrainPending when native code still holds an object after the time limit. Objective-C then stays closing, and another call goes on waiting. After a successful close, the references Objective-C still holds fail with ClosedAttachment, and the next use connects again.
+ (BOOL)closeWithTimeoutMilliseconds:(uint64_t)timeoutMilliseconds error:(NSError *_Nullable *_Nullable)error;
@end

NS_ASSUME_NONNULL_END
