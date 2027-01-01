#import "objc-night-feeder.h"

@implementation ObjcNightFeeder

- (void)feed:(int32_t)grams completion:(void (^)(int32_t result, NSError *_Nullable error))completion {
    completion(grams * 3, nil);
}

- (void)lampWithCompletion:(void (^)(NSString *_Nullable result, NSError *_Nullable error))completion {
    completion(@"lit", nil);
}

- (BOOL)shiftWithResult:(int32_t *)result error:(NSError **)error {
    (void)error;
    *result = 2;
    return YES;
}

@end
