#import "objc-scale.h"

@implementation ObjcScale

- (BOOL)weigh:(PantryItem *)item result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    *result = item.grams * 2;
    return YES;
}

@end
