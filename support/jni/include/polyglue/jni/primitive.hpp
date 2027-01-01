#ifndef POLYGLUE_JNI_PRIMITIVE_HPP
#define POLYGLUE_JNI_PRIMITIVE_HPP

#include <jni.h>

namespace polyglue::jni {

// The names JNI gives to one type of a parameter, a field and a result. An object has the functions of jobject, whatever its class.
template <auto Argument, auto Field, auto Call, auto StaticCall>
struct Members {
    static constexpr auto argument = Argument;
    static constexpr auto field = Field;
    static constexpr auto call = Call;
    static constexpr auto staticCall = StaticCall;
};

template <typename Type, auto New, auto Get, auto Set>
struct Elements {
    using Array = Type;
    static constexpr auto newArray = New;
    static constexpr auto getRegion = Get;
    static constexpr auto setRegion = Set;
};

template <typename T>
struct Primitive;

template <>
struct Primitive<jobject> : Members<&jvalue::l, &JNIEnv::GetObjectField, &JNIEnv::CallObjectMethodA, &JNIEnv::CallStaticObjectMethodA> {};

template <>
struct Primitive<jboolean> : Members<&jvalue::z, &JNIEnv::GetBooleanField, &JNIEnv::CallBooleanMethodA, &JNIEnv::CallStaticBooleanMethodA>, Elements<jbooleanArray, &JNIEnv::NewBooleanArray, &JNIEnv::GetBooleanArrayRegion, &JNIEnv::SetBooleanArrayRegion> {
    static constexpr const char* descriptor = "Z";
};

template <>
struct Primitive<jbyte> : Members<&jvalue::b, &JNIEnv::GetByteField, &JNIEnv::CallByteMethodA, &JNIEnv::CallStaticByteMethodA>, Elements<jbyteArray, &JNIEnv::NewByteArray, &JNIEnv::GetByteArrayRegion, &JNIEnv::SetByteArrayRegion> {
    static constexpr const char* descriptor = "B";
};

template <>
struct Primitive<jshort> : Members<&jvalue::s, &JNIEnv::GetShortField, &JNIEnv::CallShortMethodA, &JNIEnv::CallStaticShortMethodA>, Elements<jshortArray, &JNIEnv::NewShortArray, &JNIEnv::GetShortArrayRegion, &JNIEnv::SetShortArrayRegion> {
    static constexpr const char* descriptor = "S";
};

template <>
struct Primitive<jint> : Members<&jvalue::i, &JNIEnv::GetIntField, &JNIEnv::CallIntMethodA, &JNIEnv::CallStaticIntMethodA>, Elements<jintArray, &JNIEnv::NewIntArray, &JNIEnv::GetIntArrayRegion, &JNIEnv::SetIntArrayRegion> {
    static constexpr const char* descriptor = "I";
};

template <>
struct Primitive<jlong> : Members<&jvalue::j, &JNIEnv::GetLongField, &JNIEnv::CallLongMethodA, &JNIEnv::CallStaticLongMethodA>, Elements<jlongArray, &JNIEnv::NewLongArray, &JNIEnv::GetLongArrayRegion, &JNIEnv::SetLongArrayRegion> {
    static constexpr const char* descriptor = "J";
};

template <>
struct Primitive<jfloat> : Members<&jvalue::f, &JNIEnv::GetFloatField, &JNIEnv::CallFloatMethodA, &JNIEnv::CallStaticFloatMethodA>, Elements<jfloatArray, &JNIEnv::NewFloatArray, &JNIEnv::GetFloatArrayRegion, &JNIEnv::SetFloatArrayRegion> {
    static constexpr const char* descriptor = "F";
};

template <>
struct Primitive<jdouble> : Members<&jvalue::d, &JNIEnv::GetDoubleField, &JNIEnv::CallDoubleMethodA, &JNIEnv::CallStaticDoubleMethodA>, Elements<jdoubleArray, &JNIEnv::NewDoubleArray, &JNIEnv::GetDoubleArrayRegion, &JNIEnv::SetDoubleArrayRegion> {
    static constexpr const char* descriptor = "D";
};

}  // namespace polyglue::jni

#endif
