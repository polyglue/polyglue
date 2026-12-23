#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Objective-C as one host of the process. The actions run one after another on one thread.
@interface ObjcHost : NSObject

/// Runs one action, such as join, verify, attach, detach, meet or miss, with the name of a host and reports whether it is done. Raises an exception after a failure.
+ (BOOL)run:(NSString *)action other:(NSString *)other;

@end

/// Runs one action from C and returns one when it is done, zero when it is not, and minus one after a failure, which it prints.
FOUNDATION_EXTERN int32_t objc_host_run(const char *action, const char *other);

NS_ASSUME_NONNULL_END
