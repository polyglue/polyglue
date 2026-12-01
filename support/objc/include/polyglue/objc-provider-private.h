#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/abi.h>

NS_ASSUME_NONNULL_BEGIN

// Owns one provider reference of the C ABI for the generated Objective-C adapters.
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcProvider : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initTakingOwner:(polyglue_token)owner;
- (polyglue_status)readOwner:(polyglue_token *)owner;
@end

NS_ASSUME_NONNULL_END
