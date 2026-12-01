#ifndef POLYGLUE_JNI_BYTE_SLOT_HPP
#define POLYGLUE_JNI_BYTE_SLOT_HPP

#include <jni.h>
#include <polyglue/value.h>

#include <cstdint>

namespace polyglue::jni {

// Reads one UTF-8 slot of a Kotlin byte array table for as long as it lives.
class ByteSlot {
   public:
    ByteSlot(JNIEnv* env, jobjectArray failure, jsize index) noexcept : storedEnv(env) {
        storedArray = static_cast<jbyteArray>(env->GetObjectArrayElement(failure, index));

        if (env->ExceptionCheck() || storedArray == nullptr) {
            env->ExceptionClear();
            storedArray = nullptr;
            return;
        }

        storedSize = env->GetArrayLength(storedArray);
        storedBytes = env->GetByteArrayElements(storedArray, nullptr);

        if (storedBytes == nullptr) {
            env->ExceptionClear();
            storedSize = 0;
        }
    }

    ByteSlot(const ByteSlot&) = delete;
    ByteSlot& operator=(const ByteSlot&) = delete;

    ~ByteSlot() {
        if (storedBytes != nullptr) {
            storedEnv->ReleaseByteArrayElements(storedArray, storedBytes, JNI_ABORT);
        }

        if (storedArray != nullptr) {
            storedEnv->DeleteLocalRef(storedArray);
        }
    }

    bool empty() const noexcept {
        return storedBytes == nullptr || storedSize == 0;
    }

    polyglue_bytes_view view() const noexcept {
        return polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(storedBytes), static_cast<std::uint64_t>(storedBytes == nullptr ? 0 : storedSize)};
    }

   private:
    JNIEnv* storedEnv;
    jbyteArray storedArray = nullptr;
    jbyte* storedBytes = nullptr;
    jsize storedSize = 0;
};

}  // namespace polyglue::jni

#endif
