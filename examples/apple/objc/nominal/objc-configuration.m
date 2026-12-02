#import "objc-configuration.h"

@implementation ObjcConfiguration
- (ModesEnvelope *)configure:(ModesEnvelope *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (BOOL)invalidResultWithResult:(ModesMode *)result error:(NSError **)error {
    (void)error;
    *result = ModesModeCurrent;
    return YES;
}

- (BOOL)invalidFlagsWithResult:(ModesAccess *)result error:(NSError **)error {
    (void)error;
    *result = (ModesAccess)2;
    return YES;
}

- (BOOL)select:(ModesMode)mode access:(ModesAccess)access result:(ModesMode *)result error:(NSError **)error {
    (void)error;
    *result = access == ModesAccessNone ? ModesModeCurrent : mode;
    return YES;
}
@end
