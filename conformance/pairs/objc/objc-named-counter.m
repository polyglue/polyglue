#import "objc-named-counter.h"

#import "objc-counter.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcNamedCounter {
    ObjcCounter *storedCounter;
    NSString *storedOwner;
}

- (instancetype)initWithLabel:(NSString *)label owner:(NSString *)owner {
    self = [super init];

    if (self != nil) {
        storedCounter = [[ObjcCounter alloc] initWithLabel:label start:0];
        storedOwner = [owner copy];
    }

    return self;
}

- (nullable NSString *)labelWithError:(NSError *_Nullable *_Nullable)error {
    return [storedCounter labelWithError:error];
}

- (nullable NSString *)ownerWithError:(NSError *_Nullable *_Nullable)error {
    return storedOwner;
}

- (BOOL)add:(int32_t)amount result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    return [storedCounter add:amount result:result error:error];
}

@end

NS_ASSUME_NONNULL_END
