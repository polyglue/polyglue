#import "objc-configuration.h"

#import "household-availability.h"
#import "household-envelope.h"
#import "household-sharing.h"

@implementation ObjcConfiguration
- (HouseholdEnvelope *)configure:(HouseholdEnvelope *)input error:(NSError **)error {
    (void)error;
    return input;
}

- (BOOL)invalidResultWithResult:(HouseholdAvailability *)result error:(NSError **)error {
    (void)error;
    *result = HouseholdAvailabilityCurrent;
    return YES;
}

- (BOOL)invalidFlagsWithResult:(HouseholdSharing *)result error:(NSError **)error {
    (void)error;
    *result = (HouseholdSharing)2;
    return YES;
}

- (BOOL)select:(HouseholdAvailability)availability sharing:(HouseholdSharing)sharing result:(HouseholdAvailability *)result error:(NSError **)error {
    (void)error;
    *result = sharing == HouseholdSharingNone ? HouseholdAvailabilityCurrent : availability;
    return YES;
}
@end
