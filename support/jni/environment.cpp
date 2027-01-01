#include <polyglue/failure.hpp>
#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/errors.hpp>

namespace polyglue::jni {

void Environment::refuse(const char* message) {
    throw detail::Failure::make(Status::InvalidArgument, "", "call", message);
}

RuntimeError Environment::taken() const noexcept {
    const Local<jthrowable> error(storedEnvironment, storedEnvironment->ExceptionOccurred());
    storedEnvironment->ExceptionClear();

    try {
        return Errors::read(*this, error.get());
    } catch (...) {
        // The exception could not describe itself, such as without memory.
        storedEnvironment->ExceptionClear();
        return RuntimeError(Status::ProviderFailed);
    }
}

}  // namespace polyglue::jni
