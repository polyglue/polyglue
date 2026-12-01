#import "objc-visitor.h"

@implementation ObjcVisitor

- (BOOL)walk:(PolyGlueTasksStep)arg1 count:(int32_t)arg2 result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    int32_t total = 0;

    for (int32_t index = 1; index <= arg2; ++index) {
        int32_t value = 0;

        if (!arg1(index, &value, error)) {
            return NO;
        }

        total += value;
    }

    self.kept = arg1;
    *result = total;
    return YES;
}

@end
