#include <polyglue/jni/errors.hpp>
#include <polyglue/jni/native-function.hpp>
#include <polyglue/jni/operation.hpp>
#include <polyglue/jni/work.hpp>
#include <string>

namespace polyglue::jni {

void Operation::succeed(const Environment& env, jobject outcome, jobject value) {
    static const ClassLookup type("polyglue/support/AsyncOutcome");
    // clang-format off
    static const MethodLookup method(type, "succeed", [](const Environment&) { return std::string("(Ljava/lang/Object;)V"); });
    // clang-format on
    env->CallVoidMethod(outcome, method.get(env), value);
    // Code that continues after the answer keeps its own failures.
    env->ExceptionClear();
}

void Operation::fail(const Environment& env, jobject outcome, const RuntimeError& error) {
    static const ClassLookup type("polyglue/support/AsyncOutcome");
    // clang-format off
    static const MethodLookup method(type, "fail", [](const Environment&) { return std::string("(Lpolyglue/support/PolyGlueRuntimeError;)V"); });
    // clang-format on
    const auto failure = Errors::write(env, error);
    env->CallVoidMethod(outcome, method.get(env), failure.get());
    env->ExceptionClear();
}

jobject Operation::refuse(const Environment& env, const RuntimeError& error) {
    static const ClassLookup type("polyglue/support/FutureCalls");
    // clang-format off
    static const StaticMethodLookup method(type, "refuse", [](const Environment&) { return std::string("(Lpolyglue/support/PolyGlueRuntimeError;)Ljava/util/concurrent/CompletableFuture;"); });
    // clang-format on
    const auto failure = Errors::write(env, error);
    return env.created(env->CallStaticObjectMethod(type.get(env).get(), method.get(env), failure.get())).release();
}

}  // namespace polyglue::jni

using polyglue::jni::Environment;
using polyglue::jni::Errors;
using polyglue::jni::Native;
using polyglue::jni::NativeFunction;
using polyglue::jni::Operation;
using polyglue::jni::Work;

// clang-format off
extern "C" {

JNIEXPORT void JNICALL Java_polyglue_support_NativeCall_watch(JNIEnv* jni, jobject self, jobject outcome) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<Operation>(env, self).watch(env, outcome); });
}

JNIEXPORT void JNICALL Java_polyglue_support_NativeCall_cancel(JNIEnv* jni, jobject self) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<Operation>(env, self).cancel(); });
}

JNIEXPORT jobject JNICALL Java_polyglue_support_ProviderCall_invoke(JNIEnv* jni, jobject self, jobject continuation) {
    return NativeFunction::run(jni, [&](Environment& env) { return Native::self<Work>(env, self).invoke(env, continuation); });
}

JNIEXPORT void JNICALL Java_polyglue_support_ProviderCall_succeed(JNIEnv* jni, jobject self, jobject value) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<Work>(env, self).succeed(env, value); });
}

JNIEXPORT void JNICALL Java_polyglue_support_ProviderCall_fail(JNIEnv* jni, jobject self, jthrowable failure) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<Work>(env, self).fail(Errors::read(env, failure)); });
}

JNIEXPORT void JNICALL Java_polyglue_support_ProviderCall_onCancel(JNIEnv* jni, jobject self, jobject stop) {
    NativeFunction::run(jni, [&](Environment& env) { Native::self<Work>(env, self).onCancel(env, stop); });
}

}
// clang-format on
