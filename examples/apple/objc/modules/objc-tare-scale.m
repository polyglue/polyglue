#import "objc-tare-scale.h"

@implementation ObjcTareScale

- (BOOL)weigh:(PantryItem *)arg1 result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    *result = arg1.grams - 3;
    return YES;
}

- (BOOL)tareWithResult:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    *result = 3;
    return YES;
}

@end
