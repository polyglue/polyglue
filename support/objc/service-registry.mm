#import <polyglue/objc/service-registry.h>

#include <polyglue/objc/attachment.hpp>
#include <polyglue/objc/binding.hpp>
#include <polyglue/objc/failures.hpp>
#include <polyglue/runtime-call.hpp>

using polyglue::detail::RuntimeCall;
using polyglue::objc::Attachment;
using polyglue::objc::Binding;
using polyglue::objc::Failures;

// clang-format off
@implementation PolyGlueServiceRegistry

+ (BOOL)set:(id)type object:(id)object error:(NSError **)error {
    return Failures::run("", error, [&] {
        const auto &binding = Binding::find(type);
        const auto owner = binding.provide(object);
        RuntimeCall runtime;
        runtime.require(polyglue_service_set(binding.key(), owner.token(), runtime.details()));
    });
}

+ (id)get:(id)type error:(NSError **)error {
    id service = nil;
    Failures::run("", error, [&] { service = Binding::find(type).service(); });
    return service;
}

+ (BOOL)clear:(id)type error:(NSError **)error {
    return Failures::run("", error, [&] {
        RuntimeCall runtime;
        runtime.require(polyglue_service_clear(Binding::find(type).key(), runtime.details()));
    });
}

+ (BOOL)contains:(id)type error:(NSError **)error {
    uint8_t present = 0;
    const auto answered = Failures::run("", error, [&] {
        RuntimeCall runtime;
        runtime.require(polyglue_service_contains(Binding::find(type).key(), &present, runtime.details()));
    });
    return answered && present != 0;
}

+ (BOOL)closeWithTimeoutMilliseconds:(uint64_t)timeoutMilliseconds error:(NSError **)error {
    return Failures::run("", error, [&] { Attachment::close(timeoutMilliseconds); });
}

@end
// clang-format on
