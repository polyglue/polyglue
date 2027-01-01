#include <polyglue/jni/machine.hpp>
#include <polyglue/jni/thread.hpp>
#include <polyglue/runtime-error.hpp>

namespace polyglue::jni {

Thread::Thread() noexcept {
    auto* vm = Machine::vm();
    void* environment = nullptr;

    if (vm == nullptr) {
        return;
    }

    const auto status = vm->GetEnv(&environment, JNI_VERSION_1_6);

    if (status == JNI_OK) {
        storedEnvironment = static_cast<JNIEnv*>(environment);
    } else if (status == JNI_EDETACHED) {
#if defined(__ANDROID__)
        storedAttached = vm->AttachCurrentThread(&storedEnvironment, nullptr) == JNI_OK;
#else
        storedAttached = vm->AttachCurrentThread(&environment, nullptr) == JNI_OK;
        storedEnvironment = storedAttached ? static_cast<JNIEnv*>(environment) : nullptr;
#endif
    }
}

Thread::~Thread() {
    if (storedAttached) {
        Machine::vm()->DetachCurrentThread();
    }
}

JNIEnv* Thread::require() const {
    if (storedEnvironment == nullptr) {
        throw RuntimeError(Status::HostLost);
    }

    return storedEnvironment;
}

}  // namespace polyglue::jni
