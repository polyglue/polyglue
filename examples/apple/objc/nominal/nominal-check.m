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
    id<ModesConfiguration> api = [ModesConfigurationService getWithError:&error];
    require(api != nil && error == nil);

    ModesAccess mask = ModesAccessRead | ModesAccessRemote;
    require(mask == UINT32_C(2147483649));
    ModesSettings *settings = [[ModesSettings alloc] initWithMode:ModesModeDefault access:mask];
    ModesEnvelope *envelope = [[ModesEnvelope alloc] initWithSettings:settings];
    ModesEnvelope *response = [api configure:envelope error:&error];
    require([response isEqual:envelope] && response.hash == envelope.hash);

    ModesMode mode = ModesModeCurrent;
    require([api select:ModesModeDefault access:ModesAccessAll result:&mode error:&error] && mode == INT32_MIN);
    require(![api select:(ModesMode)42 access:ModesAccessNone result:&mode error:&error] && error.code == PolyGlueStatusInvalidArgument);
    require(![api invalidResultWithResult:&mode error:&error] && error.code == PolyGlueStatusInvalidDescriptor && mode == INT32_MIN);
}

static void verifyObjcProvider(void) {
    NSError *error = nil;
    require([ModesConfigurationService set:[[ObjcConfiguration alloc] init] error:&error]);
    require(verify_configuration_service() == POLYGLUE_OK);

    id<ModesConfiguration> api = [ModesConfigurationService getWithError:&error];
    require(api != nil && error == nil);
    ModesAccess mask = ModesAccessNone;
    require(![api invalidFlagsWithResult:&mask error:&error] && error.code == PolyGlueStatusInvalidDescriptor && mask == ModesAccessNone);
    require([ModesConfigurationService clearWithError:&error]);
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
