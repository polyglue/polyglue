#include <algorithm>
#include <polyglue/failure.hpp>
#include <polyglue/jni/binding.hpp>
#include <polyglue/jni/lookup.hpp>
#include <polyglue/jni/machine.hpp>
#include <polyglue/jni/text.hpp>
#include <polyglue/runtime.hpp>

namespace polyglue::jni {

jint Machine::load(JavaVM* vm) noexcept {
    void* environment = nullptr;

    if (vm == nullptr || vm->GetEnv(&environment, JNI_VERSION_1_6) != JNI_OK) {
        return JNI_ERR;
    }

    auto* env = static_cast<JNIEnv*>(environment);
    storedVm = vm;
    Lookup::forgetAll(env);

    // The class that loads the library gives its class loader here, which must see the support. FindClass of a native thread sees the classes of the system alone.
    const Local<jclass> known(env, env->FindClass("polyglue/support/Services"));
    const Local<jclass> type(env, known ? env->FindClass("java/lang/Class") : nullptr);
    const Local<jclass> loaderType(env, type ? env->FindClass("java/lang/ClassLoader") : nullptr);
    const auto getClassLoader = loaderType ? env->GetMethodID(type.get(), "getClassLoader", "()Ljava/lang/ClassLoader;") : nullptr;
    storedLoadClass = getClassLoader == nullptr ? nullptr : env->GetMethodID(loaderType.get(), "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    const Local<jobject> loader(env, storedLoadClass == nullptr ? nullptr : env->CallObjectMethod(known.get(), getClassLoader));

    if (!loader || env->ExceptionCheck() == JNI_TRUE) {
        return JNI_ERR;
    }

    if (storedLoader != nullptr) {
        env->DeleteWeakGlobalRef(storedLoader);
    }

    storedLoader = env->NewWeakGlobalRef(loader.get());
    return storedLoader != nullptr && Binding::bindCreators() == Status::Ok ? JNI_VERSION_1_6 : JNI_ERR;
}

Local<jclass> Machine::find(const Environment& env, const std::string& name) {
    const Local<jobject> loader(env.get(), env->NewLocalRef(storedLoader));

    if (!loader) {
        throw RuntimeError(Status::HostLost);
    }

    std::string dotted = name;
    std::ranges::replace(dotted, '/', '.');
    const auto text = Text::write(env, dotted);
    auto found = static_cast<jclass>(env->CallObjectMethod(loader.get(), storedLoadClass, text.get()));

    if (env->ExceptionCheck() == JNI_TRUE) {
        env->ExceptionClear();
        throw detail::Failure::make(Status::IncompatibleContract, "", "load", "The class " + dotted + " is not in the app. A tool that shrinks the app needs a rule that keeps it");
    }

    return {env.get(), found};
}

abi::Token Machine::attachment() {
    abi::Token scope{};
    const auto status = host().scope(storedVm, scope);

    if (status != Status::Ok) {
        throw RuntimeError(status);
    }

    return scope;
}

Status Machine::close(std::uint64_t timeoutMilliseconds) noexcept {
    return host().close(timeoutMilliseconds);
}

void Machine::hold(abi::Token ticket) {
    detail::Runtime::hold(ticket, attachment());
}

// The JVM knows the threads that belong to it.
std::uint8_t POLYGLUE_CALL Machine::isCurrent(void* vm) noexcept {
    void* environment = nullptr;
    return static_cast<JavaVM*>(vm)->GetEnv(&environment, JNI_VERSION_1_6) == JNI_OK ? 1 : 0;
}

detail::HostAttachment& Machine::host() noexcept {
    static detail::HostAttachment stored(isCurrent);
    return stored;
}

}  // namespace polyglue::jni
