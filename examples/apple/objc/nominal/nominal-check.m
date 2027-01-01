#import <polyglue/objc/error.h>
#import <polyglue/objc/service-registry.h>
#include <stdio.h>
#include <stdlib.h>

@import Household;

#include "household-interop.h"
#import "objc-configuration.h"

static void require(BOOL condition) {
    if (!condition) {
        abort();
    }
}

static void verifyCppProvider(void) {
    require(set_cpp_configuration_service() == POLYGLUE_OK);
    NSError *error = nil;
    id<HouseholdConfiguration> api = [PolyGlueServiceRegistry get:@protocol(HouseholdConfiguration) error:&error];
    require(api != nil && error == nil);

    HouseholdSharing mask = HouseholdSharingRead | HouseholdSharingRemote;
    require(mask == UINT32_C(2147483649));
    HouseholdSettings *settings = [[HouseholdSettings alloc] initWithAvailability:HouseholdAvailabilityDefault sharing:mask];
    HouseholdEnvelope *envelope = [[HouseholdEnvelope alloc] initWithSettings:settings];
    HouseholdEnvelope *response = [api configure:envelope error:&error];
    require([response isEqual:envelope] && response.hash == envelope.hash);

    HouseholdAvailability availability = HouseholdAvailabilityCurrent;
    require([api select:HouseholdAvailabilityDefault sharing:HouseholdSharingAll result:&availability error:&error] && availability == INT32_MIN);
    require(![api select:(HouseholdAvailability)42 sharing:HouseholdSharingNone result:&availability error:&error] && error.code == PolyGlueStatusInvalidArgument);
    require(![api invalidResultWithResult:&availability error:&error] && error.code == PolyGlueStatusInvalidDescriptor && availability == INT32_MIN);
}

static void verifyObjcProvider(void) {
    NSError *error = nil;
    require([PolyGlueServiceRegistry set:@protocol(HouseholdConfiguration) object:[[ObjcConfiguration alloc] init] error:&error]);
    require(verify_configuration_service() == POLYGLUE_OK);

    id<HouseholdConfiguration> api = [PolyGlueServiceRegistry get:@protocol(HouseholdConfiguration) error:&error];
    require(api != nil && error == nil);
    HouseholdSharing mask = HouseholdSharingNone;
    require(![api invalidFlagsWithResult:&mask error:&error] && error.code == PolyGlueStatusInvalidDescriptor && mask == HouseholdSharingNone);
    require([PolyGlueServiceRegistry clear:@protocol(HouseholdConfiguration) error:&error]);
}

int main(void) {
    @autoreleasepool {
        @autoreleasepool {
            verifyCppProvider();
            verifyObjcProvider();
        }
        puts("Objective-C enum and flags interop passed");
    }
}
