#import "objc-aviary.h"

@implementation ObjcAviary

- (NSString *)nameWithError:(NSError **)error {
    (void)error;
    return @"aviary";
}

- (void)singWithCompletion:(void (^)(NSString *_Nullable result, NSError *_Nullable error))completion {
    completion(@"tweet", nil);
}

@end
