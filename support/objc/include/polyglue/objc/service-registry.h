#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The one object of each service, which every language of the app reaches. A service is named by its generated protocol or class, such as `@protocol(ShopCart)` or `[ShopClock class]`.
NS_SWIFT_NAME(ObjcServiceRegistry)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueServiceRegistry : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// Sets the object every language reaches. The last one set wins.
+ (BOOL)set:(id)type object:(id)object error:(NSError **)error NS_SWIFT_NAME(set(_:object:));
/// A reference to the service, which reaches the object that is set at each call. It can be taken before one is set.
+ (nullable id)get:(id)type error:(NSError **)error NS_SWIFT_NAME(get(_:));
+ (BOOL)clear:(id)type error:(NSError **)error NS_SWIFT_NAME(clear(_:));
+ (BOOL)contains:(id)type error:(NSError **)error __attribute__((swift_error(nonnull_error))) NS_SWIFT_NAME(contains(_:));
/// Clears the services Objective-C set and waits until the other languages have released its objects and blocks. The services of other languages keep working.
///
/// It fails with DrainPending when an object is still held after the time limit, and another call goes on waiting. After a successful close, the references Objective-C still holds fail with ClosedAttachment, and the next use connects again.
+ (BOOL)closeWithTimeoutMilliseconds:(uint64_t)timeoutMilliseconds error:(NSError **)error NS_SWIFT_NAME(close(timeoutMilliseconds:));
@end

NS_ASSUME_NONNULL_END
