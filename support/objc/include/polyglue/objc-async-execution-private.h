#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/async.h>

NS_ASSUME_NONNULL_BEGIN

// Owns the completion and execution tokens of one async call into an Objective-C implementation. The completion block claims it once, and a block dropped without a call fails the operation.
__attribute__((objc_subclassing_restricted))
@interface PolyGlueObjcAsyncExecution : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithCompletion:(polyglue_token)completion execution:(polyglue_token)execution contract:(polyglue_contract_id)contract;
@property(nonatomic, readonly) polyglue_token completion;
- (BOOL)isCancelled;
- (BOOL)claim;
- (void)finish;
@end

NS_ASSUME_NONNULL_END
