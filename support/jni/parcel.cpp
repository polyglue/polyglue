#include <polyglue/jni/native-function.hpp>
#include <polyglue/jni/parcel.hpp>

namespace polyglue::jni {

const Parcel& Parcel::of(const Environment& env, jobject value) {
    for (const auto* parcel = first; parcel != nullptr; parcel = parcel->storedNext) {
        if (parcel->storedType.holds(env, value)) {
            return *parcel;
        }
    }

    Environment::refuse("The value is not a record of a module with parcelable");
}

const Parcel& Parcel::of(const Environment& env, jclass type) {
    for (const auto* parcel = first; parcel != nullptr; parcel = parcel->storedNext) {
        if (env->IsSameObject(type, parcel->storedType.get(env).get()) == JNI_TRUE) {
            return *parcel;
        }
    }

    Environment::refuse("The class is not a record of a module with parcelable");
}

}  // namespace polyglue::jni

using polyglue::jni::Environment;
using polyglue::jni::NativeFunction;
using polyglue::jni::Parcel;

// clang-format off
extern "C" {

JNIEXPORT jbyteArray JNICALL Java_polyglue_support_ParcelBytes_write(JNIEnv* jni, jclass, jobject value) {
    return NativeFunction::run(jni, [&](Environment& env) {
        Environment::require(value);
        return static_cast<jbyteArray>(Parcel::of(env, value).write(env, value).release());
    });
}

JNIEXPORT jobject JNICALL Java_polyglue_support_ParcelBytes_nativeRead(JNIEnv* jni, jclass, jclass type, jbyteArray bytes) {
    return NativeFunction::run(jni, [&](Environment& env) { return Parcel::of(env, type).read(env, bytes).release(); });
}

}
// clang-format on
