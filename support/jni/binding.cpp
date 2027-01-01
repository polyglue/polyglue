#include <algorithm>
#include <cstring>
#include <polyglue/failure.hpp>
#include <polyglue/jni/binding.hpp>
#include <polyglue/jni/class-lookup.hpp>
#include <polyglue/jni/global.hpp>
#include <polyglue/jni/machine.hpp>
#include <polyglue/jni/member-lookup.hpp>
#include <polyglue/jni/native-function.hpp>
#include <polyglue/jni/text.hpp>
#include <polyglue/jni/thread.hpp>
#include <polyglue/runtime-call.hpp>
#include <string>

namespace polyglue::jni {

Binding::Binding(std::uint32_t language, const char* name, const char* factory) noexcept : storedLanguage(language), storedName(name), storedFactory(factory), storedNext(first) {
    first = this;
}

const Binding& Binding::find(Environment& env, jclass type) {
    static const ClassLookup classes("java/lang/Class");
    // clang-format off
    static const MethodLookup getName(classes, "getName", [](const Environment&) { return std::string("()Ljava/lang/String;"); });
    // clang-format on
    Environment::require(type);
    const auto text = env.created(static_cast<jstring>(env->CallObjectMethod(type, getName.get(env))));
    const auto dotted = Text::read(env, text.get());
    auto name = dotted;
    std::ranges::replace(name, '.', '/');

    for (const auto* binding = first; binding != nullptr; binding = binding->storedNext) {
        if (binding->storedName == name) {
            return *binding;
        }
    }

    throw detail::Failure::make(Status::InvalidArgument, dotted, "call", dotted + " is not an interface of the IDL that the app binary has");
}

Status Binding::bindCreators() noexcept {
    const auto kotlin = static_cast<Status>(polyglue_service_bind_creator(abi::serviceLanguageKotlin, Machine::vm(), createKotlin, nullptr));
    const auto java = static_cast<Status>(polyglue_service_bind_creator(abi::serviceLanguageJava, Machine::vm(), createJava, nullptr));

    // A new class loader has other classes, so the first call creates each service again.
    for (const auto* binding = first; binding != nullptr; binding = binding->storedNext) {
        if (binding->storedFactory != nullptr) {
            (void)polyglue_service_reset_creation(binding->key(), nullptr);
        }
    }

    return kotlin == Status::Ok ? java : kotlin;
}

abi::Status POLYGLUE_CALL Binding::createKotlin(void*, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) {
    return create(abi::serviceLanguageKotlin, key, implementation, details);
}

abi::Status POLYGLUE_CALL Binding::createJava(void*, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) {
    return create(abi::serviceLanguageJava, key, implementation, details);
}

abi::Status Binding::create(std::uint32_t language, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) noexcept {
    const std::string_view name(reinterpret_cast<const char*>(implementation.data), static_cast<std::size_t>(implementation.size));

    try {
        for (const auto* binding = first; binding != nullptr; binding = binding->storedNext) {
            if (binding->storedFactory != nullptr && binding->storedLanguage == language && std::memcmp(binding->key().contract.digest, key.contract.digest, sizeof(key.contract.digest)) == 0) {
                binding->create();
                return Status::Ok;
            }
        }

        throw RuntimeError(Status::MissingService);
    } catch (...) {
        const std::string_view identity(reinterpret_cast<const char*>(key.identity.data), static_cast<std::size_t>(key.identity.size));
        const auto error = detail::Failure::current(identity, "create");

        try {
            const auto message = "Creating " + std::string(name) + " for " + std::string(identity) + " failed: " + error.what();
            return detail::Failure::publish(details, detail::Failure::make(error.status(), identity, "create", message));
        } catch (...) {
            return detail::Failure::publish(details, error);
        }
    }
}

void Binding::create() const {
    const Thread thread;
    Environment env(thread.require());
    const auto type = Machine::find(env, storedFactory);
    const auto method = env->GetStaticMethodID(type.get(), "create", ("()L" + std::string(storedName) + ";").c_str());
    env.check();
    const auto implementation = env.created(env->CallStaticObjectMethod(type.get(), method));
    const auto owner = provide(env, implementation.get(), nullptr);
    detail::RuntimeCall runtime;
    runtime.require(polyglue_service_set(key(), owner.token(), runtime.details()));
}

}  // namespace polyglue::jni

using polyglue::jni::Binding;
using polyglue::jni::Environment;
using polyglue::jni::NativeFunction;

// clang-format off
extern "C" {

JNIEXPORT void JNICALL Java_polyglue_support_Services_set(JNIEnv* jni, jclass, jclass type, jobject implementation, jobject scope) {
    NativeFunction::run(jni, [&](Environment& env) {
        const auto& binding = Binding::find(env, type);
        const auto owner = binding.provide(env, implementation, scope);
        polyglue::detail::RuntimeCall runtime;
        runtime.require(polyglue_service_set(binding.key(), owner.token(), runtime.details()));
    });
}

JNIEXPORT jobject JNICALL Java_polyglue_support_Services_get(JNIEnv* jni, jclass, jclass type) {
    return NativeFunction::run(jni, [&](Environment& env) { return Binding::find(env, type).service(env).release(); });
}

JNIEXPORT void JNICALL Java_polyglue_support_Services_clear(JNIEnv* jni, jclass, jclass type) {
    NativeFunction::run(jni, [&](Environment& env) {
        polyglue::detail::RuntimeCall runtime;
        runtime.require(polyglue_service_clear(Binding::find(env, type).key(), runtime.details()));
    });
}

JNIEXPORT jboolean JNICALL Java_polyglue_support_Services_contains(JNIEnv* jni, jclass, jclass type) {
    return NativeFunction::run(jni, [&](Environment& env) {
        std::uint8_t present = 0;
        polyglue::detail::RuntimeCall runtime;
        runtime.require(polyglue_service_contains(Binding::find(env, type).key(), &present, runtime.details()));
        return static_cast<jboolean>(present);
    });
}

JNIEXPORT void JNICALL Java_polyglue_support_Services_close(JNIEnv* jni, jclass, jlong timeoutMillis) {
    NativeFunction::run(jni, [&](Environment& env) {
        if (timeoutMillis < 0) {
            Environment::refuse("The time limit is negative");
        }

        polyglue::jni::Global::drain(env.get());

        if (const auto status = polyglue::jni::Machine::close(static_cast<std::uint64_t>(timeoutMillis)); status != polyglue::Status::Ok) {
            throw polyglue::RuntimeError(status);
        }
    });
}

}
// clang-format on
