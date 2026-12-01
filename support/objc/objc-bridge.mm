#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-provider.h>

namespace polyglue {

BOOL ObjcBridge::check(polyglue_status status, NSError **error) {
    if (error != nullptr) {
        const char *name = polyglue_status_name(status);
        NSString *description = [NSString stringWithFormat:@"PolyGlue status %s (%u)", name != nullptr ? name : "UNKNOWN_STATUS", status];
        *error = status == POLYGLUE_OK ? nil : [NSError errorWithDomain:PolyGlueObjcErrorDomain code:status userInfo:@{NSLocalizedDescriptionKey : description}];
    }

    return status == POLYGLUE_OK ? YES : NO;
}

polyglue_status ObjcBridge::providerFailure(NSError *error) {
    if ([error.domain isEqualToString:PolyGlueObjcErrorDomain] && error.code > POLYGLUE_OK && error.code <= POLYGLUE_PROVIDER_FAILED) {
        return static_cast<polyglue_status>(error.code);
    }

    return POLYGLUE_PROVIDER_FAILED;
}

void POLYGLUE_CALL ObjcBridge::destroyProvider(void *cookie) {
    @autoreleasepool {
        id provider = (__bridge_transfer id)cookie;
        (void)provider;
    }
}

}  // namespace polyglue
