#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// Feeds the generated glue references that ended before Objective-C could keep them, as a host that closes during a call does.
@interface TasksRefusals : NSObject
+ (BOOL)refusesEndedReferences;
@end

NS_ASSUME_NONNULL_END
