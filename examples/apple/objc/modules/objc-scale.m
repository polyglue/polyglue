#import "objc-scale.h"

@implementation ObjcScale

- (BOOL)weigh:(PolyGluePantryItem *)arg1 result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    *result = arg1.grams * 2;
    return YES;
}

@end
