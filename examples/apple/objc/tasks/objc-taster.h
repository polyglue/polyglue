#import "objc-tasks-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C taster that calls the C++ step block it receives and keeps it to prove the block ends with the call.
@interface ObjcTaster : NSObject <TasksTaster>
@property(nonatomic, nullable, copy) TasksStep kept;
@end

NS_ASSUME_NONNULL_END
