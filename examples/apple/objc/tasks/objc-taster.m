#import "objc-taster.h"

@implementation ObjcTaster

- (BOOL)taste:(TasksStep)arg1 count:(int32_t)arg2 result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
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

// Sums the optional C++ step block over the count, or answers -1 without one.
- (BOOL)retaste:(int32_t)arg1 step:(nullable TasksStep)arg2 result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    if (arg2 == nil) {
        *result = -1;
        return YES;
    }

    int32_t total = 0;

    for (int32_t index = 1; index <= arg1; ++index) {
        int32_t value = 0;

        if (!arg2(index, &value, error)) {
            return NO;
        }

        total += value;
    }

    *result = total;
    return YES;
}

// Hands the C++ survey a step block that multiplies by ten.
- (BOOL)survey:(int32_t)arg1 survey:(TasksSurvey)arg2 result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    TasksStep tens = ^BOOL(int32_t index, int32_t *value, NSError **failure) {
      (void)failure;
      *value = index * 10;
      return YES;
    };
    return arg2(arg1, tens, result, error);
}

// Asks the C++ brand for a transform and applies it to one text.
- (nullable NSString *)brand:(TasksBrand)arg1 error:(NSError *_Nullable *_Nullable)error {
    TasksTransform transform = arg1(@"<", error);

    if (transform == nil) {
        return nil;
    }

    return transform(@"x", error);
}

static TasksTransform prefixed(NSString *prefix) {
    return ^NSString *_Nullable(NSString *text, NSError **failure) {
        (void)failure;
        return [prefix stringByAppendingString:text];
    };
}

// Returns a tray of Objective-C transforms that C++ owns after this call.
- (nullable TasksTray *)tray:(NSString *)arg1 error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    TasksTransform spare = ^NSString *_Nullable(NSString *text, NSError **failure) {
        (void)failure;
        return [text stringByAppendingString:@"?"];
    };
    return [[TasksTray alloc] initWithName:@"objc" transform:prefixed(arg1) spare:spare];
}

// Keeps the tray, so its C++ transform works after this call.
- (nullable NSString *)load:(TasksTray *)arg1 error:(NSError *_Nullable *_Nullable)error {
    self.loaded = arg1;
    return arg1.transform(@"w", error);
}

- (nullable NSString *)reload:(NSString *)arg1 error:(NSError *_Nullable *_Nullable)error {
    TasksTray *tray = self.loaded;
    return tray == nil ? @"" : tray.transform(arg1, error);
}

- (nullable NSArray<TasksTransform> *)transforms:(NSArray<NSString *> *)arg1 error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    NSMutableArray<TasksTransform> *transforms = [NSMutableArray array];

    for (NSString *prefix in arg1) {
        [transforms addObject:prefixed(prefix)];
    }

    return transforms;
}

- (nullable TasksTransformSpoilResult *)attempt:(NSString *)arg1 error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return arg1.length > 0 ? [TasksTransformSpoilResult successWithValue:prefixed(arg1)] : [TasksTransformSpoilResult failureWithError:TasksSpoilBurnt];
}

// Returns a glaze of an Objective-C transform that C++ owns after this call.
- (nullable TasksGlaze *)glazeOf:(NSString *)arg1 error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [TasksGlaze brushed:prefixed(arg1)];
}

- (nullable NSString *)glaze:(TasksGlaze *)arg1 error:(NSError *_Nullable *_Nullable)error {
    return arg1.tag == TasksGlazeTagBrushed ? arg1.brushed(@"t", error) : @"";
}

- (nullable NSDictionary<NSString *, TasksTransform> *)boards:(NSArray<NSString *> *)arg1 error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    NSMutableDictionary<NSString *, TasksTransform> *boards = [NSMutableDictionary dictionary];

    for (NSString *prefix in arg1) {
        boards[prefix] = prefixed(prefix);
    }

    return boards;
}

- (nullable NSString *)board:(NSDictionary<NSString *, TasksTransform> *)arg1 error:(NSError *_Nullable *_Nullable)error {
    NSMutableString *boarded = [NSMutableString string];

    for (NSString *key in [arg1.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
        NSString *transformed = arg1[key](@"k", error);

        if (transformed == nil) {
            return nil;
        }

        [boarded appendString:transformed];
    }

    return boarded;
}

// Returns a step block that C++ owns after this call.
- (nullable TasksStep)stepper:(int32_t)arg1 error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return ^BOOL(int32_t index, int32_t *result, NSError **failure) {
      (void)failure;
      *result = index * arg1;
      return YES;
    };
}

// Asks the C++ lambda for a receipt and reads its label.
- (nullable NSString *)label:(TasksIssue)arg1 error:(NSError *_Nullable *_Nullable)error {
    TasksReceipt *receipt = arg1(@"wheat", error);
    return receipt == nil ? nil : [receipt labelWithError:error];
}

@end
