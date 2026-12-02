#import "objc-options-store.h"

@implementation ObjcOptionsStore

- (BOOL)select:(OptionsOptions *)input result:(OptionsOptions **)result error:(NSError **)error {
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

- (BOOL)missingWithResult:(OptionsOptions **)result error:(NSError **)error {
    (void)error;
    *result = nil;
    return YES;
}

- (OptionsUInt64Array *)exact:(OptionsUInt64Array *)input error:(NSError **)error {
    (void)error;

    if (input.count == 1 && [input valueAtIndex:0] == 42) {
        return (OptionsUInt64Array *)(id)[NSNull null];
    }

    return input;
}

- (BOOL)samples:(OptionsFloat32Array *)input result:(OptionsFloat32Array **)result error:(NSError **)error {
    (void)error;
    *result = input;
    return YES;
}

- (OptionsSettings *)settings:(OptionsSettings *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (NSArray<NSString *> *)texts:(NSArray<NSString *> *)input error:(NSError **)error {
    (void)error;
    return [input isEqualToArray:@[@"reject"]] ? (NSArray<NSString *> *)(id)@[@42] : input;
}

- (OptionsBatch *)batch:(OptionsBatch *)input error:(NSError **)error {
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

- (OptionsNumericLists *)numbers:(OptionsNumericLists *)input error:(NSError **)error {
    (void)error;
    return input;
}

@end
