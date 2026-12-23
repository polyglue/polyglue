#import "objc-failure.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcFailure

+ (NSError *)errorWithReason:(NSString *)reason {
    return [NSError errorWithDomain:@"ObjcHost" code:1 userInfo:@{NSLocalizedDescriptionKey : reason}];
}

+ (BOOL)fail:(NSString *)reason error:(NSError *_Nullable *_Nullable)error {
    if (error != NULL) {
        *error = [self errorWithReason:reason];
    }

    return NO;
}

@end

NS_ASSUME_NONNULL_END
