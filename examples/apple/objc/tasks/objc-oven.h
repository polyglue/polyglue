#import "objc-tasks-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C oven whose streams come from producer blocks: counted rolls, names, a failure and an endless stream that counts how often it was asked.
@interface ObjcOven : NSObject <TasksOven>
@property(nonatomic, readonly) NSInteger asked;
@end

NS_ASSUME_NONNULL_END
