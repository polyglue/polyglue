#import "objc-configuration.h"

@implementation ObjcConfiguration
- (PolyGlueModesEnvelope *)configure:(PolyGlueModesEnvelope *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (BOOL)invalidResultWithResult:(PolyGlueModesMode *)result error:(NSError **)error {
    (void)error;
    *result = PolyGlueModesModeCurrent;
    return YES;
}

- (BOOL)invalidFlagsWithResult:(PolyGlueModesAccess *)result error:(NSError **)error {
    (void)error;
    *result = (PolyGlueModesAccess)2;
    return YES;
}

- (BOOL)select:(PolyGlueModesMode)mode access:(PolyGlueModesAccess)access result:(PolyGlueModesMode *)result error:(NSError **)error {
    (void)error;
    *result = access == PolyGlueModesAccessNone ? PolyGlueModesModeCurrent : mode;
    return YES;
}
@end
