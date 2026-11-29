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

@end
