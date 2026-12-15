#import "objc-dog.h"

@implementation ObjcDog {
    NSString *storedName;
}

- (instancetype)initWithName:(NSString *)name {
    self = [super init];
    if (self != nil) {
        storedName = [name copy];
    }

    return self;
}

- (NSString *)nameWithError:(NSError **)error {
    (void)error;
    return storedName;
}

- (NSString *)formalName:(BOOL)formal error:(NSError **)error {
    (void)error;
    return formal ? [@"Sir " stringByAppendingString:storedName] : storedName;
}

- (BOOL)legsWithResult:(int32_t *)result error:(NSError **)error {
    (void)error;
    *result = 4;
    return YES;
}

- (NSString *)bark:(int32_t)times error:(NSError **)error {
    (void)error;
    return [@"" stringByPaddingToLength:(NSUInteger)times * 3 withString:@"arf" startingAtIndex:0];
}

@end
