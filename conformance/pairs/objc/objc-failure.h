#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Creates the errors that Objective-C reports.
@interface ObjcFailure : NSObject

+ (NSError *)errorWithReason:(NSString *)reason;

/// Stores the reason and returns NO, the answer of a failed method.
+ (BOOL)fail:(NSString *)reason error:(NSError *_Nullable *_Nullable)error;

@end

NS_ASSUME_NONNULL_END
