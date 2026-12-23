#ifndef POLYGLUE_JNI_ERRORS_HPP
#define POLYGLUE_JNI_ERRORS_HPP

#include <jni.h>
#include <polyglue/error-details.h>

#include <cstdint>
#include <memory>
#include <polyglue/jni-byte-slot.hpp>
#include <string_view>

namespace polyglue::jni {

// Moves error details between the C ABI and Kotlin. A Kotlin implementation reports its failure in three UTF-8 slots, and a failed native call reaches Kotlin as a PolyGlueRuntimeError that carries the details.
class Errors {
   public:
    static constexpr jsize slots = 3;

    // Publishes what a Kotlin implementation reported, naming this operation and the provider phase when Kotlin left them empty.
    static void publish(JNIEnv* env, jobjectArray failure, Status status, abi::ErrorDetails** details, std::string_view operation) noexcept {
        if (failure == nullptr || details == nullptr || status == Status::Ok) {
            return;
        }

        const ByteSlot reportedOperation(env, failure, 0);
        const ByteSlot reportedPhase(env, failure, 1);
        const ByteSlot message(env, failure, 2);
        const auto operationView = reportedOperation.empty() ? view(operation) : reportedOperation.view();
        const auto phaseView = reportedPhase.empty() ? view("provider") : reportedPhase.view();
        polyglue_error_details_publish(details, status, operationView, phaseView, message.view());
    }

    // Describes a failure that native code found, which the JVM did not describe. Null means that no memory was left for the details.
    static abi::ErrorDetails* describe(Status status, std::string_view operation, std::string_view message) noexcept {
        abi::ErrorDetails* details = nullptr;
        polyglue_error_details_publish(&details, status, view(operation), view("provider"), view(message));
        return details;
    }

    // Raises a failed call in Kotlin with its details. Without details, or when the exception cannot be built, Kotlin raises the bare status itself.
    static void raise(JNIEnv* env, abi::Status status, abi::ErrorDetails* details) noexcept {
        const std::unique_ptr<abi::ErrorDetails, decltype(&polyglue_error_details_destroy)> owned(details, polyglue_error_details_destroy);

        if (!owned || env->ExceptionCheck()) {
            return;
        }

        const auto type = env->FindClass("polyglue/support/PolyGlueRuntimeError");

        if (type == nullptr) {
            env->ExceptionClear();
            return;
        }

        const auto factory = env->GetStaticMethodID(type, "failure", "(I[B[B[B)Lpolyglue/support/PolyGlueRuntimeError;");
        const auto operation = bytes(env, polyglue_error_details_operation(owned.get()));
        const auto phase = bytes(env, polyglue_error_details_phase(owned.get()));
        const auto message = bytes(env, polyglue_error_details_message(owned.get()));

        if (factory == nullptr || operation == nullptr || phase == nullptr || message == nullptr) {
            env->ExceptionClear();
            return;
        }

        const auto error = static_cast<jthrowable>(env->CallStaticObjectMethod(type, factory, static_cast<jint>(status), operation, phase, message));

        if (error == nullptr || env->ExceptionCheck()) {
            env->ExceptionClear();
            return;
        }

        env->Throw(error);
    }

    // Copies one part of the details into a new Java byte array: 0 is the operation, 1 the phase and 2 the message. Null details give a null array.
    static jbyteArray part(JNIEnv* env, const abi::ErrorDetails* details, int index) noexcept {
        if (details == nullptr) {
            return nullptr;
        }

        const auto text = index == 0 ? polyglue_error_details_operation(details) : index == 1 ? polyglue_error_details_phase(details)
                                                                                              : polyglue_error_details_message(details);
        return bytes(env, text);
    }

   private:
    static abi::BytesView view(std::string_view text) noexcept {
        return abi::BytesView{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static jbyteArray bytes(JNIEnv* env, abi::BytesView text) noexcept {
        const auto array = env->NewByteArray(static_cast<jsize>(text.size));

        if (array == nullptr) {
            return nullptr;
        }

        env->SetByteArrayRegion(array, 0, static_cast<jsize>(text.size), reinterpret_cast<const jbyte*>(text.data));
        return array;
    }
};

}  // namespace polyglue::jni

#endif
