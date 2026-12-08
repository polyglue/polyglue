#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/abi.h>

NS_ASSUME_NONNULL_BEGIN

// Owns one provider reference of the C ABI for the generated Objective-C adapters.
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcProvider : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initTakingOwner:(polyglue::abi::Token)owner;
- (polyglue::Status)readOwner:(polyglue::abi::Token *)owner;
@end

// Every generated proxy and call-only class holds the provider owner it calls through, so a derived or base view can reuse that owner.
@protocol PolyGlueObjcOwned <NSObject>
@property(nonatomic, readonly) PolyGlueObjcProvider *polyglueOwner;
@end

NS_ASSUME_NONNULL_END
