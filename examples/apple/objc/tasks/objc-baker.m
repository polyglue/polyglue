#import "objc-baker.h"

#import <polyglue/objc/error.h>
#import "tasks-order.h"

@implementation ObjcBaker

- (void)bake:(TasksOrder *)order completion:(void (^)(int32_t, NSError *_Nullable))completion {
    const int32_t doubled = order.size * 2;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion(doubled, nil);
    });
}

- (void)label:(TasksOrder *)order completion:(void (^)(NSString *_Nullable, NSError *_Nullable))completion {
    // Half of a surrogate pair is not text, so this result cannot cross.
    if ([order.name isEqualToString:@"broken"]) {
        const unichar half = 0xD800;
        completion([NSString stringWithCharacters:&half length:1], nil);
        return;
    }

    completion([@"label " stringByAppendingString:order.name], nil);
}

- (void)maybe:(NSString *)name completion:(void (^)(NSString *_Nullable, NSError *_Nullable))completion {
    if ([name isEqualToString:@"drop"]) {
        return;
    }

    if ([name isEqualToString:@"raise"]) {
        [NSException raise:NSInvalidArgumentException format:@"No baker is named raise"];
    }

    completion([name isEqualToString:@"none"] ? nil : [name stringByAppendingString:@"?"], nil);
}

- (void)ready:(BOOL)on completion:(void (^)(BOOL, NSError *_Nullable))completion {
    completion(!on, nil);
}

- (void)resetWithCompletion:(void (^)(NSError *_Nullable))completion {
    completion([NSError errorWithDomain:PolyGlueErrorDomain code:PolyGlueStatusDeadlineExceeded userInfo:@{NSLocalizedDescriptionKey : @"The oven is still cold"}]);
}

@end
