#ifndef POLYGLUE_JNI_VALUES_HPP
#define POLYGLUE_JNI_VALUES_HPP

#include <jni.h>
#include <polyglue/abi.h>

#include <array>
#include <bit>
#include <cstddef>

namespace polyglue::jni {

template <typename Integer>
jlong encode(Integer value) noexcept {
    return std::bit_cast<jlong>(static_cast<uint64_t>(value));
}

template <typename Integer>
Integer decode(jlong value) noexcept {
    return static_cast<Integer>(value);
}

inline jint status_word(polyglue_status status) noexcept {
    return std::bit_cast<jint>(status);
}

template <std::size_t Size>
bool matches(JNIEnv* env, jlongArray array) noexcept {
    return array != nullptr && env->GetArrayLength(array) == static_cast<jsize>(Size);
}

template <std::size_t Size>
bool read(JNIEnv* env, jlongArray array, std::array<jlong, Size>& words) noexcept {
    if (!matches<Size>(env, array)) {
        return false;
    }

    if constexpr (Size != 0) {
        env->GetLongArrayRegion(array, 0, static_cast<jsize>(Size), words.data());
    }

    return !env->ExceptionCheck();
}

template <std::size_t Size>
bool write(JNIEnv* env, jlongArray array, const std::array<jlong, Size>& words) noexcept {
    if (!matches<Size>(env, array)) {
        return false;
    }

    if constexpr (Size != 0) {
        env->SetLongArrayRegion(array, 0, static_cast<jsize>(Size), words.data());
    }

    return !env->ExceptionCheck();
}

inline bool read_token(JNIEnv* env, jlongArray array, polyglue_token& token) noexcept {
    std::array<jlong, 4> words{};

    if (!read(env, array, words)) {
        return false;
    }

    token = {{decode<uint64_t>(words[0]), decode<uint64_t>(words[1])}, decode<uint64_t>(words[2]), decode<uint64_t>(words[3])};
    return true;
}

inline bool write_token(JNIEnv* env, jlongArray array, polyglue_token token) noexcept {
    const auto words = std::array{encode(token.origin[0]), encode(token.origin[1]), encode(token.context), encode(token.ticket)};
    return write(env, array, words);
}

inline polyglue_status publish_owner(JNIEnv* env, jlongArray output, polyglue_token owner) noexcept {
    if (write_token(env, output, owner)) {
        return POLYGLUE_OK;
    }

    polyglue_provider_release(owner);
    return POLYGLUE_INVALID_ARGUMENT;
}

}  // namespace polyglue::jni

#endif
