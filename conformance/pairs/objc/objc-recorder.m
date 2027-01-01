#import "objc-recorder.h"

#import <polyglue/objc/error.h>
#import "pairs-roster.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcRecorder

- (instancetype)initWithProvider:(NSString *)provider {
    self = [super init];

    if (self != nil) {
        _provider = [provider copy];
    }

    return self;
}

- (void)run:(ObjcTable *)table next:(id _Nullable (^)(id value))next echo:(id _Nullable (^)(id value))echo {
    for (NSUInteger index = 0; index < table.values.count; ++index) {
        id value = table.values[index];
        [self require:[ObjcTable value:next(value) isSame:[table follow:value error:NULL]] id:table.ids[index] usage:@"input-output"];
        [self require:[ObjcTable value:echo(value) isSame:value] id:table.ids[index] usage:@"round-trip"];
    }
}

- (void)require:(BOOL)condition id:(NSString *)caseId usage:(NSString *)usage {
    NSError *error = nil;

    if (!condition) {
        [NSException raise:NSInternalInconsistencyException format:@"%@ %@ objc->%@ returned another value", caseId, usage, self.provider];
    }

    // A value without a name is only checked, because its case has one more value after it.
    if (caseId.length != 0 && ![PairsRoster passed:caseId usage:usage consumer:@"objc" provider:self.provider error:&error]) {
        [NSException raise:NSInternalInconsistencyException format:@"%@", error];
    }
}

+ (NSInteger)failure:(BOOL (^)(NSError *_Nullable *_Nullable error))call {
    NSError *error = nil;
    return call(&error) ? PolyGlueStatusOk : error.code;
}

+ (BOOL)becomes:(BOOL (^)(void))condition {
    for (NSInteger attempt = 0; attempt < 10000; ++attempt) {
        if (condition()) {
            return YES;
        }

        [NSThread sleepForTimeInterval:0.001];
    }

    return NO;
}

@end

NS_ASSUME_NONNULL_END
