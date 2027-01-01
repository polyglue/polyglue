#include <polyglue/data.h>

#include <memory>
#include <polyglue/jni/data.hpp>
#include <polyglue/jni/loan.hpp>
#include <polyglue/jni/native-function.hpp>
#include <polyglue/runtime.hpp>
#include <span>
#include <vector>

namespace polyglue::jni {

abi::Token Data::token(const Environment& env, jobject data) {
    Environment::require(data);
    return Native::self<Reference>(env, data).token();
}

Local<jobject> Data::wrap(const Environment& env, abi::Token data) {
    return adopt(env, detail::DataOwner::retain(data));
}

Local<jobject> Data::adopt(const Environment& env, detail::DataOwner owner) {
    return create(env, std::make_unique<Reference>(std::move(owner)));
}

Local<jobject> Data::borrow(const Environment& env, abi::Token data) {
    return create(env, std::make_unique<Reference>(data));
}

Local<jobject> Data::create(const Environment& env, std::unique_ptr<Native> data) {
    static const ClassLookup type("polyglue/support/PolyGlueData");
    static const MethodLookup constructor(type, "<init>", Native::constructorSignature);
    return Native::wrap(env, type, constructor, std::move(data));
}

}  // namespace polyglue::jni

using polyglue::jni::Data;
using polyglue::jni::Environment;
using polyglue::jni::Native;
using polyglue::jni::NativeFunction;

// clang-format off
extern "C" {

JNIEXPORT jobject JNICALL Java_polyglue_support_PolyGlueData_allocate(JNIEnv* jni, jclass, jlong size) {
    return NativeFunction::run(jni, [&](Environment& env) {
        polyglue::abi::Token owner{};
        polyglue::detail::RuntimeCall runtime;
        runtime.require(polyglue_data_allocate(polyglue::detail::Runtime::context(), static_cast<std::uint64_t>(size), &owner, runtime.details()));
        return Data::adopt(env, polyglue::detail::DataOwner(owner)).release();
    });
}

JNIEXPORT jobject JNICALL Java_polyglue_support_PolyGlueData_copyOf(JNIEnv* jni, jclass, jbyteArray bytes) {
    return NativeFunction::run(jni, [&](Environment& env) {
        Environment::require(bytes);
        std::vector<std::uint8_t> copy(static_cast<std::size_t>(env->GetArrayLength(bytes)));
        env->GetByteArrayRegion(bytes, 0, static_cast<jsize>(copy.size()), reinterpret_cast<jbyte*>(copy.data()));
        polyglue::abi::Token owner{};
        polyglue::detail::RuntimeCall runtime;
        runtime.require(polyglue_data_copy(polyglue::detail::Runtime::context(), {copy.data(), copy.size()}, &owner, runtime.details()));
        return Data::adopt(env, polyglue::detail::DataOwner(owner)).release();
    });
}

JNIEXPORT void JNICALL Java_polyglue_support_PolyGlueData_nativeCopyCount(JNIEnv* env, jclass, jlongArray output) {
    std::uint64_t copies = 0;
    std::uint64_t bytes = 0;
    polyglue_data_copy_count(&copies, &bytes);
    const jlong counts[] = {static_cast<jlong>(copies), static_cast<jlong>(bytes)};
    env->SetLongArrayRegion(output, 0, 2, counts);
}

JNIEXPORT jlong JNICALL Java_polyglue_support_PolyGlueData_getSize(JNIEnv* jni, jobject self) {
    return NativeFunction::run(jni, [&](Environment& env) {
        std::uint64_t size = 0;
        polyglue::detail::RuntimeCall runtime;
        runtime.require(polyglue_data_size(Data::token(env, self), &size, runtime.details()));
        return static_cast<jlong>(size);
    });
}

JNIEXPORT jobject JNICALL Java_polyglue_support_PolyGlueData_slice(JNIEnv* jni, jobject self, jlong offset, jlong length) {
    return NativeFunction::run(jni, [&](Environment& env) {
        polyglue::abi::Token slice{};
        polyglue::detail::RuntimeCall runtime;
        runtime.require(polyglue_data_slice(Data::token(env, self), static_cast<std::uint64_t>(offset), static_cast<std::uint64_t>(length), &slice, runtime.details()));
        return Data::adopt(env, polyglue::detail::DataOwner(slice)).release();
    });
}

JNIEXPORT jbyteArray JNICALL Java_polyglue_support_PolyGlueData_toByteArray(JNIEnv* jni, jobject self) {
    return NativeFunction::run(jni, [&](Environment& env) {
        polyglue::jni::Local<jbyteArray> result;
        polyglue::jni::Loan<const std::uint8_t> loan(Data::token(env, self));
        loan.lend([&] {
            const std::span<const std::uint8_t> bytes = loan;
            const auto size = static_cast<jsize>(bytes.size());
            result = env.created(env->NewByteArray(size));
            env->SetByteArrayRegion(result.get(), 0, size, reinterpret_cast<const jbyte*>(bytes.data()));
        });
        return result.release();
    });
}

JNIEXPORT void JNICALL Java_polyglue_support_PolyGlueData_write(JNIEnv* jni, jobject self, jbyteArray source, jlong offset) {
    NativeFunction::run(jni, [&](Environment& env) {
        Environment::require(source);
        const auto size = env->GetArrayLength(source);
        polyglue::jni::Loan<std::uint8_t> loan(Data::token(env, self));
        loan.lend([&] {
            const std::span<std::uint8_t> bytes = loan;

            if (offset < 0 || static_cast<std::uint64_t>(offset) > bytes.size() || static_cast<std::uint64_t>(size) > bytes.size() - static_cast<std::uint64_t>(offset)) {
                Environment::refuse("The bytes end after the storage");
            }

            env->GetByteArrayRegion(source, 0, size, reinterpret_cast<jbyte*>(bytes.data() + offset));
        });
    });
}

}
// clang-format on
