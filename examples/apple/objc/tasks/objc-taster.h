#import "tasks-step.h"
#import "tasks-taster.h"
#import "tasks-tray.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C taster that calls the C++ step block it receives and keeps it to prove the block ends with the call.
@interface ObjcTaster : NSObject <TasksTaster>
@property(nonatomic, nullable, copy) TasksStep kept;
// The tray the last load call kept, whose C++ transform works after that call.
@property(nonatomic, nullable, strong) TasksTray *loaded;
@end

NS_ASSUME_NONNULL_END
