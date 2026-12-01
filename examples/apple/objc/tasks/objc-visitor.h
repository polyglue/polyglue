#import "polyglue-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C visitor that calls the C++ step block it receives and keeps it to prove the block ends with the call.
@interface ObjcVisitor : NSObject <PolyGlueTasksVisitor>
@property(nonatomic, nullable, copy) PolyGlueTasksStep kept;
@end

NS_ASSUME_NONNULL_END
