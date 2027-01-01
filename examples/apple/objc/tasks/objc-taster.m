#import "objc-taster.h"

#import <polyglue/objc/result.h>
#import "tasks-brand.h"
#import "tasks-glaze.h"
#import "tasks-issue.h"
#import "tasks-receipt.h"
#import "tasks-spoil.h"
#import "tasks-step.h"
#import "tasks-survey.h"
#import "tasks-transform.h"
#import "tasks-tray.h"

@implementation ObjcTaster

- (BOOL)taste:(TasksStep)step count:(int32_t)count result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    int32_t total = 0;

    for (int32_t index = 1; index <= count; ++index) {
        int32_t value = 0;

        if (!step(index, &value, error)) {
            return NO;
        }

        total += value;
    }

    self.kept = step;
    *result = total;
    return YES;
}

// Sums the optional C++ step block over the count, or answers -1 without one.
- (BOOL)retaste:(int32_t)count step:(nullable TasksStep)step result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    if (step == nil) {
        *result = -1;
        return YES;
    }

    int32_t total = 0;

    for (int32_t index = 1; index <= count; ++index) {
        int32_t value = 0;

        if (!step(index, &value, error)) {
            return NO;
        }

        total += value;
    }

    *result = total;
    return YES;
}

// Hands the C++ survey a step block that multiplies by ten.
- (BOOL)survey:(int32_t)count survey:(TasksSurvey)survey result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    TasksStep tens = ^BOOL(int32_t index, int32_t *value, NSError **failure) {
      (void)failure;
      *value = index * 10;
      return YES;
    };
    return survey(count, tens, result, error);
}

// Asks the C++ brand for a transform and applies it to one text.
- (nullable NSString *)brand:(TasksBrand)brand error:(NSError *_Nullable *_Nullable)error {
    TasksTransform transform = brand(@"<", error);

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
- (nullable TasksTray *)tray:(NSString *)prefix error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    TasksTransform spare = ^NSString *_Nullable(NSString *text, NSError **failure) {
        (void)failure;
        return [text stringByAppendingString:@"?"];
    };
    return [[TasksTray alloc] initWithName:@"objc" transform:prefixed(prefix) spare:spare];
}

// Keeps the tray, so its C++ transform works after this call.
- (nullable NSString *)load:(TasksTray *)tray error:(NSError *_Nullable *_Nullable)error {
    self.loaded = tray;
    return tray.transform(@"w", error);
}

- (nullable NSString *)reload:(NSString *)text error:(NSError *_Nullable *_Nullable)error {
    TasksTray *tray = self.loaded;
    return tray == nil ? @"" : tray.transform(text, error);
}

- (nullable NSArray<TasksTransform> *)transforms:(NSArray<NSString *> *)prefixes error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    NSMutableArray<TasksTransform> *transforms = [NSMutableArray array];

    for (NSString *prefix in prefixes) {
        [transforms addObject:prefixed(prefix)];
    }

    return transforms;
}

- (nullable PolyGlueResult<TasksTransform, NSNumber *> *)attempt:(NSString *)prefix error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return prefix.length > 0 ? [PolyGlueResult success:prefixed(prefix)] : [PolyGlueResult failure:@(TasksSpoilBurnt)];
}

// Returns a glaze of an Objective-C transform that C++ owns after this call.
- (nullable TasksGlaze *)glazeOf:(NSString *)prefix error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return [TasksGlaze brushed:prefixed(prefix)];
}

- (nullable NSString *)glaze:(TasksGlaze *)glaze error:(NSError *_Nullable *_Nullable)error {
    return glaze.tag == TasksGlazeTagBrushed ? glaze.brushed(@"t", error) : @"";
}

- (nullable NSDictionary<NSString *, TasksTransform> *)boards:(NSArray<NSString *> *)prefixes error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    NSMutableDictionary<NSString *, TasksTransform> *boards = [NSMutableDictionary dictionary];

    for (NSString *prefix in prefixes) {
        boards[prefix] = prefixed(prefix);
    }

    return boards;
}

- (nullable NSString *)board:(NSDictionary<NSString *, TasksTransform> *)transforms error:(NSError *_Nullable *_Nullable)error {
    NSMutableString *boarded = [NSMutableString string];

    for (NSString *key in [transforms.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
        NSString *transformed = transforms[key](@"k", error);

        if (transformed == nil) {
            return nil;
        }

        [boarded appendString:transformed];
    }

    return boarded;
}

// Returns a step block that C++ owns after this call.
- (nullable TasksStep)stepper:(int32_t)factor error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    return ^BOOL(int32_t index, int32_t *result, NSError **failure) {
      (void)failure;
      *result = index * factor;
      return YES;
    };
}

- (BOOL)spare:(int32_t)factor result:(TasksStep _Nullable *_Nonnull)result error:(NSError *_Nullable *_Nullable)error {
    *result = factor == 0 ? nil : [self stepper:factor error:error];
    return YES;
}

// Asks the C++ lambda for a receipt and reads its label.
- (nullable NSString *)label:(TasksIssue)issue error:(NSError *_Nullable *_Nullable)error {
    TasksReceipt *receipt = issue(@"wheat", error);
    return receipt == nil ? nil : [receipt labelWithError:error];
}

@end
