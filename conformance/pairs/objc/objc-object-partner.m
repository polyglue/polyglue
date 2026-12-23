#import "objc-object-partner.h"

#import "objc-counter.h"
#import "objc-failure.h"
#import "objc-named-counter.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcObjectPartner ()

@property(atomic, copy, nullable) PairsStep kept;
@property(atomic, copy, nullable) PairsStep late;

@end

@implementation ObjcObjectPartner

- (nullable id<PairsCounter>)createCounter:(NSString *)label start:(int32_t)start error:(NSError *_Nullable *_Nullable)error {
    return [[ObjcCounter alloc] initWithLabel:label start:start];
}

- (nullable id<PairsNamedCounter>)createNamed:(NSString *)label owner:(NSString *)owner error:(NSError *_Nullable *_Nullable)error {
    return [[ObjcNamedCounter alloc] initWithLabel:label owner:owner];
}

- (nullable id<PairsCounter>)echoCounter:(id<PairsCounter>)counter error:(NSError *_Nullable *_Nullable)error {
    return counter;
}

- (nullable id<PairsCounter>)echoNamed:(id<PairsNamedCounter>)counter error:(NSError *_Nullable *_Nullable)error {
    return counter;
}

- (nullable NSString *)useCounter:(id<PairsCounter>)counter amount:(int32_t)amount error:(NSError *_Nullable *_Nullable)error {
    int32_t total = 0;
    NSString *label = [counter labelWithError:error];
    return label != nil && [counter add:amount result:&total error:error] ? [NSString stringWithFormat:@"%@:%d", label, total] : nil;
}

- (nullable NSString *)useNamed:(id<PairsNamedCounter>)counter amount:(int32_t)amount error:(NSError *_Nullable *_Nullable)error {
    NSString *owner = [counter ownerWithError:error];
    NSString *used = owner == nil ? nil : [self useCounter:counter amount:amount error:error];
    NSRange colon = [used rangeOfString:@":" options:NSBackwardsSearch];
    return used == nil ? nil : [NSString stringWithFormat:@"%@:%@%@", [used substringToIndex:colon.location], owner, [used substringFromIndex:colon.location]];
}

- (BOOL)callScoped:(PairsStep)step result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    self.late = step;
    *result = 0;

    for (int32_t value = 1; value <= 3; ++value) {
        int32_t answer = 0;

        if (!step(value, &answer, error)) {
            return NO;
        }

        *result += answer;
    }

    return YES;
}

- (BOOL)refusesLateStepWithResult:(BOOL *)result error:(NSError *_Nullable *_Nullable)error {
    int32_t answer = 0;
    NSError *late = nil;
    PairsStep step = self.late;
    *result = step != nil && !step(1, &answer, &late);
    return YES;
}

- (BOOL)keep:(PairsStep)step error:(NSError *_Nullable *_Nullable)error {
    self.kept = step;
    return YES;
}

- (BOOL)callKept:(int32_t)value result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    PairsStep step = self.kept;
    return step != nil ? step(value, result, error) : [ObjcFailure fail:@"The Objective-C partner holds no step" error:error];
}

- (BOOL)forgetWithError:(NSError *_Nullable *_Nullable)error {
    self.kept = nil;
    return YES;
}

- (BOOL)callOnce:(PairsStep)step value:(int32_t)value result:(BOOL *)result error:(NSError *_Nullable *_Nullable)error {
    int32_t answer = 0;
    NSError *second = nil;

    if (!step(value, &answer, error)) {
        return NO;
    }

    *result = !step(value, &answer, &second);
    return YES;
}

- (nullable PairsStep)createStep:(int32_t)amount error:(NSError *_Nullable *_Nullable)error {
    return ^BOOL(int32_t value, int32_t *result, __unused NSError **error) {
      *result = value + amount;
      return YES;
    };
}

@end

NS_ASSUME_NONNULL_END
