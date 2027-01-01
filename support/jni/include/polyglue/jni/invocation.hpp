#ifndef POLYGLUE_JNI_INVOCATION_HPP
#define POLYGLUE_JNI_INVOCATION_HPP

#include <jni.h>

#include <polyglue/jni/environment.hpp>
#include <polyglue/jni/member-lookup.hpp>
#include <polyglue/jni/slot.hpp>
#include <polyglue/jni/thread.hpp>
#include <string>

namespace polyglue::jni {

template <typename Language, typename Signature>
class Invocation;

// A call from C++ to a method of an object of the JVM, on any thread.
template <typename Language, typename R, typename... T>
class Invocation<Language, R(T...)> {
   public:
    static auto call(jobject target, const MethodLookup& method, const typename Convert<T, Language>::Value&... values) {
        const Thread thread;
        Environment env(thread.require());
        const Arguments<Language, T...> arguments(env, values...);
        return Slot<R, Language>::call(env, target, method.get(env), arguments.values());
    }

    static std::string descriptor(const Environment& env) { return "(" + Arguments<Language, T...>::descriptors(env) + ")" + Slot<R, Language>::descriptor(env); }

    // The same method when it answers later.
    static std::string asyncDescriptor(const Environment& env, const char* continuation) { return "(" + Arguments<Language, T...>::descriptors(env) + continuation + ")" + Language::future; }
};

}  // namespace polyglue::jni

#endif
