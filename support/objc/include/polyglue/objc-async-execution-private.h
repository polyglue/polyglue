#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/async.h>

NS_ASSUME_NONNULL_BEGIN

// Owns the completion and execution tokens of one async call into an Objective-C implementation. The completion block claims it once, and a block dropped without a call fails the operation.
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcAsyncExecution : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithCompletion:(polyglue::abi::Token)completion execution:(polyglue::abi::Token)execution contract:(polyglue::abi::ContractId)contract;
@property(nonatomic, readonly) polyglue::abi::Token completion;
- (BOOL)isCancelled;
- (BOOL)claim;
- (void)finish;
@end

NS_ASSUME_NONNULL_END
