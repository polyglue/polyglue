#import "objc-baker.h"

@implementation ObjcBaker

- (void)bake:(TasksOrder *)order completion:(void (^)(int32_t, NSError *_Nullable))completion {
    const int32_t doubled = order.size * 2;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion(doubled, nil);
    });
}

- (void)label:(TasksOrder *)order completion:(void (^)(NSString *_Nullable, NSError *_Nullable))completion {
    completion([@"label " stringByAppendingString:order.name], nil);
}

- (void)maybe:(NSString *)name completion:(void (^)(NSString *_Nullable, NSError *_Nullable))completion {
    if ([name isEqualToString:@"drop"]) {
        return;
    }

    completion([name isEqualToString:@"none"] ? nil : [name stringByAppendingString:@"?"], nil);
}

- (void)ready:(BOOL)on completion:(void (^)(BOOL, NSError *_Nullable))completion {
    completion(!on, nil);
}

- (void)resetWithCompletion:(void (^)(NSError *_Nullable))completion {
    completion([NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusInvalidState userInfo:nil]);
}

@end
