#import <polyglue/objc-bridge-private.h>
#import <polyglue/objc-inheritance-private.h>

#import <objc/runtime.h>

#include <cstdlib>

namespace polyglue {

BOOL ObjcInheritance::lend(id value, Protocol *base, PolyGlueObjcProvider *__strong *provider, NSError **error) {
    Protocol *chosen = nil;
    *provider = nil;

    for (Class owner = object_getClass(value); owner != Nil; owner = class_getSuperclass(owner)) {
        unsigned int count = 0;
        Protocol *__unsafe_unretained *protocols = class_copyProtocolList(owner, &count);

        for (unsigned int index = 0; index < count; index += 1) {
            collect(protocols[index], base, chosen);
        }

        free(protocols);
    }

    if (chosen == nil) {
        return YES;
    }

    // The generated service class of the protocol lends it. Without it the module that declares the protocol was not linked, and binding the base alone would drop the derived operations.
    NSString *serviceName = [NSStringFromProtocol(chosen) stringByAppendingString:@"Service"];
    Class service = NSClassFromString(serviceName);

    if (service == Nil || ![service conformsToProtocol:@protocol(PolyGlueObjcLending)]) {
        return ObjcBridge::check(Status::InvalidState, error);
    }

    *provider = [(Class<PolyGlueObjcLending>)service polyglueLend:value error:error];
    return *provider != nil;
}

void ObjcInheritance::collect(Protocol *candidate, Protocol *base, Protocol *__strong &chosen) {
    if (marked(candidate) && candidate != base && protocol_conformsToProtocol(candidate, base) && (chosen == nil || protocol_conformsToProtocol(candidate, chosen))) {
        chosen = candidate;
    }

    unsigned int count = 0;
    Protocol *__unsafe_unretained *adopted = protocol_copyProtocolList(candidate, &count);

    for (unsigned int index = 0; index < count; index += 1) {
        collect(adopted[index], base, chosen);
    }

    free(adopted);
}

// Only a generated protocol adopts the marker itself. A protocol that refines a generated one inherits it without adopting it.
BOOL ObjcInheritance::marked(Protocol *candidate) {
    unsigned int count = 0;
    Protocol *__unsafe_unretained *adopted = protocol_copyProtocolList(candidate, &count);
    BOOL found = NO;

    for (unsigned int index = 0; index < count && !found; index += 1) {
        found = protocol_isEqual(adopted[index], @protocol(PolyGlueObjcInherited));
    }

    free(adopted);
    return found;
}

}  // namespace polyglue
