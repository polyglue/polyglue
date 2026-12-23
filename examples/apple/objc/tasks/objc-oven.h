#import "objc-tasks-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C oven whose streams come from producer blocks: counted rolls, names, a failure, an endless stream that counts how often it was asked, a silent stream it keeps and a dropped one.
@interface ObjcOven : NSObject <TasksOven>
@property(nonatomic, readonly) NSInteger asked;
@property(atomic, strong, nullable) PolyGlueObjcStream<NSNumber *> *waiting;
@end

NS_ASSUME_NONNULL_END
