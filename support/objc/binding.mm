#include <cstring>
#include <polyglue/objc/binding.hpp>
#include <polyglue/objc/failures.hpp>
#include <polyglue/runtime-call.hpp>
#include <string>
#include <string_view>

namespace polyglue::objc {

Binding::Binding() noexcept : storedNext(first) {
    first = this;
}

const Binding &Binding::find(id type) {
    for (const auto *binding = first; binding != nullptr; binding = binding->storedNext) {
        if ([binding->type() isEqual:type]) {
            return *binding;
        }
    }

    Failures::refuse([NSString stringWithFormat:@"%@ is not a service of the app binary. A static library needs the linker flag -ObjC", type].UTF8String);
}

void Binding::bindCreator() noexcept {
    // A binding that fails leaves the services without a creator, so their first call fails with MissingService.
    [[maybe_unused]] static const auto bound = polyglue_service_bind_creator(abi::serviceLanguageObjc, nullptr, create, nullptr);
}

abi::Status POLYGLUE_CALL Binding::create(void *, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails **details) noexcept {
    const std::string_view identity(reinterpret_cast<const char *>(key.identity.data), static_cast<std::size_t>(key.identity.size));

    @autoreleasepool {
        NSString *name = [[NSString alloc] initWithBytes:implementation.data length:static_cast<NSUInteger>(implementation.size) encoding:NSUTF8StringEncoding];

        try {
            for (const auto *binding = first; binding != nullptr; binding = binding->storedNext) {
                if (std::memcmp(binding->key().contract.digest, key.contract.digest, sizeof(key.contract.digest)) == 0) {
                    binding->create(name);
                    return Status::Ok;
                }
            }

            throw RuntimeError(Status::MissingService);
        } catch (...) {
            const auto failure = Failures::current(identity, "create");
            NSString *message = [NSString stringWithFormat:@"Creating %@ for %.*s failed: %s", name, static_cast<int>(identity.size()), identity.data(), failure.what()];
            return detail::Failure::publish(details, detail::Failure::make(failure.status(), identity, "create", message.UTF8String));
        }
    }
}

void Binding::create(NSString *name) const {
    Class implementation = NSClassFromString(name);

    if (implementation == Nil) {
        throw detail::Failure::make(Status::MissingService, "", "create", "The class is not in the app. Link it into the app binary, or set the service");
    }

    if (![implementation conformsToProtocol:type()]) {
        throw detail::Failure::make(Status::IncompatibleContract, "", "create", "The class does not conform to its protocol");
    }

    const auto owner = provide([[implementation alloc] init]);
    detail::RuntimeCall runtime;
    runtime.require(polyglue_service_set(key(), owner.token(), runtime.details()));
}

}  // namespace polyglue::objc
