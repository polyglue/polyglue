#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The success or the business failure of an operation. A number, a bool or an enum is an NSNumber.
NS_SWIFT_NAME(ObjcResult)
__attribute__((objc_subclassing_restricted))
@interface PolyGlueResult<__covariant ValueType, __covariant ErrorType> : NSObject
@property(nonatomic, readonly) BOOL isSuccess;
/// The value of a success, or nil when it has none.
@property(nonatomic, readonly, nullable) ValueType value;
/// The error of a failure, or nil when the result is a success.
@property(nonatomic, readonly, nullable) ErrorType error;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
/// A success with its value, or with nil when it has none.
+ (instancetype)success:(nullable ValueType)value;
+ (instancetype)failure:(ErrorType)error;
@end

NS_ASSUME_NONNULL_END
