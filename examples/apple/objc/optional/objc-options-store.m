#import "objc-options-store.h"

#import "options-batch.h"
#import "options-numeric-lists.h"
#import "options-options.h"
#import "options-settings.h"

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

- (NSArray<NSNumber *> *)exact:(NSArray<NSNumber *> *)input error:(NSError **)error {
    (void)error;

    if ([input isEqualToArray:@[@42]]) {
        return (NSArray<NSNumber *> *)(id)[NSNull null];
    }

    return input;
}

- (BOOL)samples:(NSArray<NSNumber *> *)input result:(NSArray<NSNumber *> **)result error:(NSError **)error {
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
