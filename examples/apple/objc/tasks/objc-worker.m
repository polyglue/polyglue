#import "objc-worker.h"

@implementation ObjcWorker

- (void)run:(PolyGlueTasksJob *)arg1 completion:(void (^)(int32_t, NSError *_Nullable))completion {
    const int32_t doubled = arg1.size * 2;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion(doubled, nil);
    });
}

- (void)label:(PolyGlueTasksJob *)arg1 completion:(void (^)(NSString *_Nullable, NSError *_Nullable))completion {
    completion([@"label " stringByAppendingString:arg1.name], nil);
}

- (void)maybe:(NSString *)arg1 completion:(void (^)(NSString *_Nullable, NSError *_Nullable))completion {
    if ([arg1 isEqualToString:@"drop"]) {
        return;
    }

    completion([arg1 isEqualToString:@"none"] ? nil : [arg1 stringByAppendingString:@"?"], nil);
}

- (void)ready:(BOOL)arg1 completion:(void (^)(BOOL, NSError *_Nullable))completion {
    completion(!arg1, nil);
}

- (void)resetWithCompletion:(void (^)(NSError *_Nullable))completion {
    completion([NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusInvalidState userInfo:nil]);
}

@end
