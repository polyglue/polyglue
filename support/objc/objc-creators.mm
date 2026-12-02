#import <objc/runtime.h>
#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-creators-private.h>

#include <cstring>

namespace polyglue {

void ObjcCreators::declare(polyglue_service_key key, const char *implementation, polyglue_service_function create) noexcept {
    const polyglue_bytes_view name{reinterpret_cast<const uint8_t *>(implementation), std::strlen(implementation)};
    polyglue_service_declare_function(key, POLYGLUE_SERVICE_LANGUAGE_OBJC, name, create);
}

polyglue_status ObjcCreators::create(polyglue_error_details **details, const char *identity, const char *implementation, Protocol *protocol, Set set) {
    @autoreleasepool {
        Class type = objc_getClass(implementation);

        if (type == Nil) {
            NSString *message = [NSString stringWithFormat:@"The Objective-C class %s named for %s is not in the app. Link the class into the app binary, or set the service in its slot", implementation, identity];
            return fail(POLYGLUE_MISSING_SERVICE, identity, message, details);
        }

        if (![type conformsToProtocol:protocol]) {
            NSString *message = [NSString stringWithFormat:@"The Objective-C class %s named for %s does not conform to %s. Declare the protocol on the class", implementation, identity, protocol_getName(protocol)];
            return fail(POLYGLUE_INCOMPATIBLE_CONTRACT, identity, message, details);
        }

        id instance = [[type alloc] init];

        if (instance == nil) {
            NSString *message = [NSString stringWithFormat:@"Creating %s for %s failed: its init returned nil", implementation, identity];
            return fail(POLYGLUE_PROVIDER_FAILED, identity, message, details);
        }

        NSError *error = nil;

        if (!set(instance, &error)) {
            NSString *message = [NSString stringWithFormat:@"Creating %s for %s failed: %@", implementation, identity, error.localizedDescription];
            return fail(ObjcBridge::providerFailure(error), identity, message, details);
        }

        return POLYGLUE_OK;
    }
}

polyglue_status ObjcCreators::fail(polyglue_status status, const char *identity, NSString *message, polyglue_error_details **details) {
    const char *text = message.UTF8String;
    const polyglue_bytes_view operation{reinterpret_cast<const uint8_t *>(identity), std::strlen(identity)};
    const polyglue_bytes_view phase{reinterpret_cast<const uint8_t *>("create"), 6};
    const polyglue_bytes_view view{reinterpret_cast<const uint8_t *>(text), std::strlen(text)};
    polyglue_error_details_publish(details, status, operation, phase, view);
    return status;
}

}  // namespace polyglue
