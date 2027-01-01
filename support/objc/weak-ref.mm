#include <polyglue/bridge.h>

#include <polyglue/objc/attachment.hpp>
#include <polyglue/objc/failures.hpp>
#include <polyglue/objc/object-reference.hpp>
#include <polyglue/objc/weak-reference.hpp>
#include <polyglue/runtime-call.hpp>
#include <utility>

using polyglue::detail::RuntimeCall;
using polyglue::objc::Failures;

// clang-format off
@implementation PolyGlueWeakRef {
    polyglue::detail::WeakOwner storedWeak;
    const polyglue::objc::Binding *storedBinding;
}

- (instancetype)initWithObject:(id)object error:(NSError **)error {
    PolyGlueWeakRef *result = nil;
    Failures::run("", error, [&] {
        if (![object conformsToProtocol:@protocol(PolyGlueObject)]) {
            Failures::refuse("The object belongs to Objective-C, so a weak variable names it");
        }

        id<PolyGlueObject> reference = object;
        polyglue::abi::Token token{};
        RuntimeCall runtime;
        runtime.require(polyglue_provider_weaken(reference.token, &token, runtime.details()));
        polyglue::detail::WeakOwner weak(token);
        polyglue::objc::Attachment::hold(token);
        result = [self initWithWeak:std::move(weak) binding:reference.binding];
    });
    return result;
}

- (instancetype)initWithWeak:(polyglue::detail::WeakOwner &&)weak binding:(const polyglue::objc::Binding &)binding {
    self = [super init];

    if (self != nil) {
        storedWeak = std::move(weak);
        storedBinding = &binding;
    }

    return self;
}

- (polyglue::abi::Token)token {
    return storedWeak.token();
}

- (id)lockWithError:(NSError **)error {
    id object = nil;
    Failures::run("", error, [&] {
        polyglue::abi::Token token{};
        uint32_t present = 0;
        RuntimeCall runtime;
        runtime.require(polyglue_weak_upgrade(storedWeak.token(), &token, &present, runtime.details()));
        const polyglue::detail::Owner owner(token);
        object = present == 0 ? nil : storedBinding->open(owner.token());
    });
    return object;
}

@end
// clang-format on
