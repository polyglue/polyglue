#import "objc-answer.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcAnswer

- (instancetype)initWithValue:(nullable id)value error:(nullable NSError *)error {
    self = [super init];

    if (self != nil) {
        _value = value;
        _error = error;
    }

    return self;
}

+ (instancetype)waitFor:(void (^)(void (^done)(id _Nullable value, NSError *_Nullable error)))start {
    dispatch_semaphore_t ended = dispatch_semaphore_create(0);
    __block ObjcAnswer *answer = nil;
    start(^(id value, NSError *error) {
      answer = [[ObjcAnswer alloc] initWithValue:value error:error];
      dispatch_semaphore_signal(ended);
    });

    if (dispatch_semaphore_wait(ended, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) != 0) {
        [NSException raise:NSInternalInconsistencyException format:@"An async operation did not end"];
    }

    return answer;
}

@end

NS_ASSUME_NONNULL_END
