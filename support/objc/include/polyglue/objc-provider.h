#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/abi.h>

NS_ASSUME_NONNULL_BEGIN

FOUNDATION_EXPORT NSErrorDomain const PGObjcErrorDomain;

NS_SWIFT_NAME(ObjcProvider)
__attribute__((objc_subclassing_restricted))
@interface PGObjcProvider : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
+ (nullable instancetype)retainingNativeOwner:(pg_token)owner error:(NSError *_Nullable *_Nullable)error NS_SWIFT_NAME(init(retainingNativeOwner:));
- (BOOL)retainNativeOwner:(pg_token *)owner error:(NSError *_Nullable *_Nullable)error;
- (BOOL)closeWithError:(NSError *_Nullable *_Nullable)error;
@end

NS_ASSUME_NONNULL_END
