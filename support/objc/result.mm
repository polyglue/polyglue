#import <polyglue/objc/result.h>

@implementation PolyGlueResult {
    BOOL storedSuccess;
    id storedValue;
}

+ (instancetype)success:(id)value {
    return [[self alloc] initWithSuccess:YES value:value];
}

+ (instancetype)failure:(id)error {
    return [[self alloc] initWithSuccess:NO value:error];
}

- (instancetype)initWithSuccess:(BOOL)success value:(id)value {
    self = [super init];

    if (self != nil) {
        storedSuccess = success;
        storedValue = value;
    }

    return self;
}

- (BOOL)isSuccess {
    return storedSuccess;
}

- (id)value {
    return storedSuccess ? storedValue : nil;
}

- (id)error {
    return storedSuccess ? nil : storedValue;
}

- (BOOL)isEqual:(id)object {
    if (![object isKindOfClass:[PolyGlueResult class]]) {
        return NO;
    }

    PolyGlueResult *other = object;
    return storedSuccess == other->storedSuccess && (storedValue == other->storedValue || [storedValue isEqual:other->storedValue]);
}

- (NSUInteger)hash {
    return [storedValue hash] * 31 + (storedSuccess ? 1 : 0);
}

@end
