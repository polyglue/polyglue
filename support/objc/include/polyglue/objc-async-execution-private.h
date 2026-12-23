#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/async.h>
#include <polyglue/status.hpp>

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
// Fails the operation. The caller reads its name, the provider phase and a message, except for a cancellation.
- (void)failWithStatus:(polyglue::Status)status;
- (void)failWithStatus:(polyglue::Status)status operation:(const char *)operation;
- (void)failWithError:(NSError *_Nullable)error operation:(const char *)operation;
- (void)failWithException:(NSException *)exception operation:(const char *)operation;
- (void)finish;
@end

NS_ASSUME_NONNULL_END
