#import "objc-tare-scale.h"

@implementation ObjcTareScale

- (BOOL)weigh:(PantryItem *)item result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    *result = item.grams - 3;
    return YES;
}

- (BOOL)tareWithResult:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    *result = 3;
    return YES;
}

@end
