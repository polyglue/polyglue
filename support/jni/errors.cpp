#include <polyglue/failure.hpp>
#include <polyglue/jni/error-type.hpp>
#include <polyglue/jni/errors.hpp>
#include <polyglue/jni/text.hpp>
#include <string>

namespace polyglue::jni {

RuntimeError Errors::read(const Environment& env, jthrowable error) {
    const auto& type = ErrorType::get();
    const auto known = env.created(env->CallStaticObjectMethod(type.type.get(env).get(), type.of.get(env), error));

    // The text of an exception can be anything, and it never fails the report of the failure itself.
    // clang-format off
    const auto text = [&](const MethodLookup& method) {
        const auto value = env.own(static_cast<jstring>(env->CallObjectMethod(known.get(), method.get(env))));
        Environment part(env.get());
        return value ? Text::read(part, value.get()) : std::string();
    };
    // clang-format on

    const auto code = env->CallIntMethod(known.get(), type.code.get(env));
    env.check();
    return detail::Failure::make(status(code), text(type.operation), text(type.phase), text(type.message));
}

Local<jthrowable> Errors::write(const Environment& env, const RuntimeError& error) {
    const auto& type = ErrorType::get();
    const auto& details = error.details();
    const auto operation = Text::write(env, details.operation());
    const auto phase = Text::write(env, details.phase());
    const auto message = Text::write(env, details.message());
    return env.created(static_cast<jthrowable>(env->CallStaticObjectMethod(type.type.get(env).get(), type.make.get(env), static_cast<jint>(error.status()), operation.get(), phase.get(), message.get())));
}

void Errors::raise(JNIEnv* env, const RuntimeError& error) noexcept {
    try {
        const Environment environment(env);
        const auto thrown = write(environment, error);
        env->Throw(thrown.get());
    } catch (...) {
        // Without memory for the error, the JVM still learns that the call failed.
        env->ExceptionClear();
        const Local<jclass> type(env, env->FindClass("java/lang/OutOfMemoryError"));

        if (type) {
            env->ThrowNew(type.get(), "PolyGlue could not describe a failure");
        }
    }
}

Status Errors::status(jint code) noexcept {
    const auto status = static_cast<Status>(code);
    // Neither describes a call that is over, so an implementation that reports one failed.
    const auto open = status == Status::Ok || status == Status::DrainPending || status == Status::NotReady;
    return open || polyglue_status_name(status) == nullptr ? Status::ProviderFailed : status;
}

}  // namespace polyglue::jni
