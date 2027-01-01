#import <Foundation/Foundation.h>
#import "objc-table.h"

NS_ASSUME_NONNULL_BEGIN

/// Compares the answers of one partner and records each passed case.
@interface ObjcRecorder : NSObject

@property(nonatomic, readonly, copy) NSString *provider;

- (instancetype)initWithProvider:(NSString *)provider NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;

/// Runs the table through both blocks, which return nil after a failure.
- (void)run:(ObjcTable *)table next:(id _Nullable (^)(id value))next echo:(id _Nullable (^)(id value))echo;

/// Raises an exception when the condition does not hold, and records the case otherwise.
- (void)require:(BOOL)condition id:(NSString *)caseId usage:(NSString *)usage;

/// Returns the status of the error that the call sets, which is ok when it succeeds.
+ (NSInteger)failure:(BOOL (^)(NSError *_Nullable *_Nullable error))call;

/// Waits up to ten seconds until the condition holds.
+ (BOOL)becomes:(BOOL (^)(void))condition;

@end

NS_ASSUME_NONNULL_END
