#import <objc/runtime.h>
#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-creators-private.h>

#include <cstring>

namespace polyglue {

void ObjcCreators::declare(abi::ServiceKey key, const char *implementation, abi::ServiceFunction create) noexcept {
    const abi::BytesView name{reinterpret_cast<const uint8_t *>(implementation), std::strlen(implementation)};
    polyglue_service_declare_function(key, abi::serviceLanguageObjc, name, create, nullptr, nullptr);
}

Status ObjcCreators::create(abi::ErrorDetails **details, const char *identity, const char *implementation, Protocol *protocol, Set set) {
    @autoreleasepool {
        Class type = objc_getClass(implementation);

        if (type == Nil) {
            NSString *message = [NSString stringWithFormat:@"The Objective-C class %s named for %s is not in the app. Link the class into the app binary, or set the service in its slot", implementation, identity];
            return fail(Status::MissingService, identity, message, details);
        }

        if (![type conformsToProtocol:protocol]) {
            NSString *message = [NSString stringWithFormat:@"The Objective-C class %s named for %s does not conform to %s. Declare the protocol on the class", implementation, identity, protocol_getName(protocol)];
            return fail(Status::IncompatibleContract, identity, message, details);
        }

        id instance = [[type alloc] init];

        if (instance == nil) {
            NSString *message = [NSString stringWithFormat:@"Creating %s for %s failed: its init returned nil", implementation, identity];
            return fail(Status::ProviderFailed, identity, message, details);
        }

        NSError *error = nil;

        if (!set(instance, &error)) {
            NSString *message = [NSString stringWithFormat:@"Creating %s for %s failed: %@", implementation, identity, error.localizedDescription];
            return fail(ObjcBridge::providerFailure(error), identity, message, details);
        }

        return Status::Ok;
    }
}

Status ObjcCreators::fail(Status status, const char *identity, NSString *message, abi::ErrorDetails **details) {
    const char *text = message.UTF8String;
    const abi::BytesView operation{reinterpret_cast<const uint8_t *>(identity), std::strlen(identity)};
    const abi::BytesView phase{reinterpret_cast<const uint8_t *>("create"), 6};
    const abi::BytesView view{reinterpret_cast<const uint8_t *>(text), std::strlen(text)};
    polyglue_error_details_publish(details, status, operation, phase, view);
    return status;
}

}  // namespace polyglue
