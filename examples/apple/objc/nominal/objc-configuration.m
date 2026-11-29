#import "objc-configuration.h"

@implementation ObjcConfiguration
- (PGModesEnvelope *)configure:(PGModesEnvelope *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (BOOL)invalidResultWithResult:(PGModesMode *)result error:(NSError **)error {
    (void)error;
    *result = PGModesModeCurrent;
    return YES;
}

- (BOOL)invalidFlagsWithResult:(PGModesAccess *)result error:(NSError **)error {
    (void)error;
    *result = (PGModesAccess)2;
    return YES;
}

- (BOOL)select:(PGModesMode)mode access:(PGModesAccess)access result:(PGModesMode *)result error:(NSError **)error {
    (void)error;
    *result = access == PGModesAccessNone ? PGModesModeCurrent : mode;
    return YES;
}
@end
