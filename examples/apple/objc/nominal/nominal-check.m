#include <stdio.h>
#include <stdlib.h>

@import Modes;

#include "modes-interop.h"
#import "objc-configuration.h"

static void require(BOOL condition) {
    if (!condition) {
        abort();
    }
}

static void verifyCppProvider(void) {
    require(set_cpp_configuration_service() == POLYGLUE_OK);
    NSError *error = nil;
    id<PolyGlueModesConfiguration> api = [PolyGlueModesConfigurationService getWithError:&error];
    require(api != nil && error == nil);

    PolyGlueModesAccess mask = PolyGlueModesAccessRead | PolyGlueModesAccessRemote;
    require(mask == UINT32_C(2147483649));
    PolyGlueModesSettings *settings = [[PolyGlueModesSettings alloc] initWithMode:PolyGlueModesModeDefault access:mask];
    PolyGlueModesEnvelope *envelope = [[PolyGlueModesEnvelope alloc] initWithSettings:settings];
    PolyGlueModesEnvelope *response = [api configure:envelope error:&error];
    require([response isEqual:envelope] && response.hash == envelope.hash);

    PolyGlueModesMode mode = PolyGlueModesModeCurrent;
    require([api select:PolyGlueModesModeDefault access:PolyGlueModesAccessAll result:&mode error:&error] && mode == INT32_MIN);
    require(![api select:(PolyGlueModesMode)42 access:PolyGlueModesAccessNone result:&mode error:&error] && error.code == PolyGlueStatusInvalidArgument);
    require(![api invalidResultWithResult:&mode error:&error] && error.code == PolyGlueStatusInvalidDescriptor && mode == INT32_MIN);
}

static void verifyObjcProvider(void) {
    NSError *error = nil;
    require([PolyGlueModesConfigurationService set:[[ObjcConfiguration alloc] init] error:&error]);
    require(verify_configuration_service() == POLYGLUE_OK);

    id<PolyGlueModesConfiguration> api = [PolyGlueModesConfigurationService getWithError:&error];
    require(api != nil && error == nil);
    PolyGlueModesAccess mask = PolyGlueModesAccessNone;
    require(![api invalidFlagsWithResult:&mask error:&error] && error.code == PolyGlueStatusInvalidDescriptor && mask == PolyGlueModesAccessNone);
    require([PolyGlueModesConfigurationService clearWithError:&error]);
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
