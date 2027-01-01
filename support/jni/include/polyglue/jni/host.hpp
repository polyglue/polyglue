#ifndef POLYGLUE_JNI_HOST_HPP
#define POLYGLUE_JNI_HOST_HPP

#include <jni.h>

#include <polyglue/jni/host-calls.hpp>

namespace polyglue::jni {

// The base of the generated class that stands for an object of the JVM that implements an interface. It declares nothing but its constructor, because a name of its own would hide a method of the IDL.
template <typename T, typename Language>
class Host : public T, public HostCalls<T, Language> {
   public:
    Host(const Environment& env, jobject object, jobject scope) : HostCalls<T, Language>(env, object, scope) {}
};

}  // namespace polyglue::jni

#endif
