#import "objc-options-store.h"

@implementation ObjcOptionsStore

- (BOOL)select:(PGOptionsOptions *)input result:(PGOptionsOptions **)result error:(NSError **)error {
    (void)error;
    *result = input;
    return YES;
}

- (BOOL)wide:(NSNumber *)value result:(NSNumber **)result error:(NSError **)error {
    (void)error;
    *result = [value isEqualToNumber:@42] ? @(-1) : value;
    return YES;
}

- (BOOL)ratio:(NSNumber *)value result:(NSNumber **)result error:(NSError **)error {
    (void)error;
    *result = value;
    return YES;
}

- (BOOL)text:(NSString *)value result:(NSString **)result error:(NSError **)error {
    (void)error;
    *result = value;
    return YES;
}

- (BOOL)missingWithResult:(PGOptionsOptions **)result error:(NSError **)error {
    (void)error;
    *result = nil;
    return YES;
}

- (PGOptionsUInt64Array *)exact:(PGOptionsUInt64Array *)input error:(NSError **)error {
    (void)error;

    if (input.count == 1 && [input valueAtIndex:0] == 42) {
        return (PGOptionsUInt64Array *)(id)[NSNull null];
    }

    return input;
}

- (BOOL)samples:(PGOptionsFloat32Array *)input result:(PGOptionsFloat32Array **)result error:(NSError **)error {
    (void)error;
    *result = input;
    return YES;
}

- (PGOptionsSettings *)settings:(PGOptionsSettings *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (NSArray<NSString *> *)texts:(NSArray<NSString *> *)input error:(NSError **)error {
    (void)error;
    return [input isEqualToArray:@[@"reject"]] ? (NSArray<NSString *> *)(id)@[@42] : input;
}

- (PGOptionsBatch *)batch:(PGOptionsBatch *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (NSArray<NSNumber *> *)boxes:(NSArray<NSNumber *> *)input error:(NSError **)error {
    (void)error;
    return [input isEqualToArray:@[@42]] ? @[@(-1)] : input;
}

- (NSArray<NSNumber *> *)bits:(NSArray<NSNumber *> *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (PGOptionsNumericLists *)numbers:(PGOptionsNumericLists *)input error:(NSError **)error {
    (void)error;
    return input;
}

@end
